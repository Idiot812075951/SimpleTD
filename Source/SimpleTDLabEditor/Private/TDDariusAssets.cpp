#include "TDLabToolset.h"

#include "Animation/AnimBlueprint.h"
#include "Animation/AnimMontage.h"
#include "AnimGraphNode_SequenceEvaluator.h"
#include "AnimGraphNode_TwoWayBlend.h"
#include "EditorReimportHandler.h"
#include "Engine/Engine.h"
#include "Hero/TDSinevaAbilities.h"
#include "Hero/TDSinevaAnimInstance.h"
#include "Hero/TDHeroSkills.h"
#include "K2Node_VariableGet.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AnimGraphNode_LocalRefPose.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "Debug/TDMasterYiFigure.h"
#include "Debug/TDSinevaFigure.h"
#include "GameFramework/PlayerController.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/MorphTarget.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshLODModel.h"
#include "AnimationBlueprintLibrary.h"
#include "Misc/FileHelper.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Blueprint/UserWidget.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/Blueprint.h"
#include "Factories/TextureFactory.h"
#include "AssetCompilingManager.h"
#include "AssetImportTask.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "Editor.h"
#include "UnrealClient.h"
#include "Materials/MaterialExpressionPower.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Factories/AnimBlueprintFactory.h"
#include "Factories/FbxFactory.h"
#include "Factories/FbxImportUI.h"
#include "Factories/FbxAnimSequenceImportData.h"
#include "Factories/FbxSkeletalMeshImportData.h"
#include "Factories/FbxStaticMeshImportData.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionConstant2Vector.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionParticleColor.h"
#include "Materials/MaterialExpressionSphereMask.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "UObject/SavePackage.h"

namespace
{
	const TCHAR* Moves[] = {TEXT("A_Darius_Attack"), TEXT("A_Darius_Q_Decimate"), TEXT("A_Darius_W_CripplingStrike"),
		TEXT("A_Darius_E_Apprehend"), TEXT("A_Darius_R_Guillotine")};
	constexpr EObjectFlags AssetFlags = RF_Public | RF_Standalone | RF_Transactional;

	FString PathFor(const FString& Name)
	{
		if (Name.Contains(TEXT("_Sineva")))
		{
			return TEXT("/Game/Sineva/") + Name;
		}
		if (Name.Contains(TEXT("_Star_")))
		{
			return TEXT("/Game/Monsters/StarDevourers/") + Name;
		}
		if (Name.StartsWith(TEXT("T_MasterYi_")))
		{
			return TEXT("/Game/MasterYi/UI/") + Name;
		}
		return (Name.Contains(TEXT("_MasterYi")) ? TEXT("/Game/MasterYi/") : TEXT("/Game/Darius/")) + Name;
	}

	template<class T>
	T* Existing(const FString& Name)
	{
		const FString Path = PathFor(Name);
		if (FindPackage(nullptr, *Path) || FPackageName::DoesPackageExist(Path))
		{
			return LoadObject<T>(nullptr, *(Path + TEXT(".") + Name));
		}
		return nullptr;
	}

	bool SaveArt(UObject* Asset, const FString& ExpectedPath = FString())
	{
		if (!Asset || Asset->GetOutermost()->GetName() != (ExpectedPath.IsEmpty() ? PathFor(Asset->GetName()) : ExpectedPath))
		{
			return false;
		}
		UPackage* Package = Asset->GetOutermost();
		const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Package, Asset, *File, Args);
	}

	template<class T>
	T* Expression(UMaterial* Material, int32 X, int32 Y)
	{
		T* Node = NewObject<T>(Material);
		Material->GetExpressionCollection().AddExpression(Node);
		Node->MaterialExpressionEditorX = X;
		Node->MaterialExpressionEditorY = Y;
		return Node;
	}

	// Blender exports the colour bytes in sRGB. FBX exposes those same bytes as linear vertex data.
	bool CorrectPalette(UMaterial* M)
	{
		UMaterialExpressionVertexColor* Palette = nullptr;
		UMaterialExpressionMultiply* Fill = nullptr;
		for (UMaterialExpression* Node : M->GetExpressions())
		{
			if (Node->IsA<UMaterialExpressionPower>())
			{
				return true;
			}
			if (Node->IsA<UMaterialExpressionVertexColor>())
			{
				Palette = CastChecked<UMaterialExpressionVertexColor>(Node);
			}
			if (UMaterialExpressionMultiply* Multiply = Cast<UMaterialExpressionMultiply>(Node))
			{
				if (Multiply->ConstB == .52f)
				{
					Fill = Multiply;
				}
			}
		}
		if (!Palette || !Fill)
		{
			return false;
		}
		M->PreEditChange(nullptr);
		Palette->MaterialExpressionEditorX = -1220;
		UMaterialExpressionPower* Linear = Expression<UMaterialExpressionPower>(M,-870,-90);
		Linear->ConstExponent = 2.22f;
		Linear->Base.Connect(0,Palette);
		M->GetEditorOnlyData()->BaseColor.Connect(0,Linear);
		Fill->A.Connect(0,Linear);
		M->PostEditChange();
		return SaveArt(M);
	}

	UMaterial* MakeMaterial(const FString& Name)
	{
		if (UMaterial* Old = Existing<UMaterial>(Name))
		{
			return Old;
		}
		UMaterial* M = NewObject<UMaterial>(CreatePackage(*PathFor(Name)), *Name, AssetFlags);
		FAssetRegistryModule::AssetCreated(M);
		M->PreEditChange(nullptr);
		const bool bSurface = Name == TEXT("M_DariusVinyl") || Name == TEXT("M_MasterYiVinyl") || Name == TEXT("M_SinevaVinyl");
		const bool bSpark = Name == TEXT("M_DariusSpark");
		UMaterialExpressionMultiply* Light = Expression<UMaterialExpressionMultiply>(M, -560, 0);
		if (Name == TEXT("M_DariusMark") || Name == TEXT("M_MasterYiLight") || Name == TEXT("M_SinevaLight"))
		{
			M->SetShadingModel(MSM_Unlit);
			M->TwoSided = true;
			M->SetMaterialUsage(Name != TEXT("M_DariusMark") ? MATUSAGE_SkeletalMesh : MATUSAGE_InstancedStaticMeshes);
			UMaterialExpressionPower* Linear = Expression<UMaterialExpressionPower>(M,-850,0);
			Linear->Base.Connect(0,Expression<UMaterialExpressionVertexColor>(M,-1140,0));
			Linear->ConstExponent = 2.2f;
			Light->A.Connect(0,Linear);
			Light->ConstB = 1.75f;
			M->GetEditorOnlyData()->EmissiveColor.Connect(0,Light);
		}
		else if (Name == TEXT("M_LabVinyl"))
		{
			UMaterialExpressionVectorParameter* Paint = Expression<UMaterialExpressionVectorParameter>(M,-920,-120);
			Paint->ParameterName = TEXT("Color");
			Paint->DefaultValue = FLinearColor(.12f,.15f,.19f);
			M->GetEditorOnlyData()->BaseColor.Connect(0,Paint);
			Light->A.Connect(0,Paint);
			Light->ConstB = .38f;
			M->GetEditorOnlyData()->EmissiveColor.Connect(0,Light);
		}
		else if (bSurface)
		{
			M->SetMaterialUsage(MATUSAGE_SkeletalMesh);
			UMaterialExpressionVertexColor* Palette = Expression<UMaterialExpressionVertexColor>(M,-940,-110);
			M->GetEditorOnlyData()->BaseColor.Connect(0,Palette);
			Light->A.Connect(0, Palette);
			Light->ConstB = .52f;
			UMaterialExpressionFresnel* Rim = Expression<UMaterialExpressionFresnel>(M,-940,220);
			Rim->Exponent = 2.f;
			UMaterialExpressionVectorParameter* Rage = Expression<UMaterialExpressionVectorParameter>(M,-940,490);
			Rage->ParameterName = TEXT("Rage");
			Rage->DefaultValue = FLinearColor::Black;
			UMaterialExpressionMultiply* Glow = Expression<UMaterialExpressionMultiply>(M,-560,350);
			Glow->A.Connect(0,Rage);
			Glow->B.Connect(0,Rim);
			UMaterialExpressionAdd* Add = Expression<UMaterialExpressionAdd>(M,-260,160);
			Add->A.Connect(0,Light);
			Add->B.Connect(0,Glow);
			M->GetEditorOnlyData()->EmissiveColor.Connect(0,Add);
		}
		else
		{
			M->SetShadingModel(MSM_Unlit);
			M->BlendMode = BLEND_Additive;
			M->TwoSided = true;
			if (bSpark)
			{
				M->SetMaterialUsage(MATUSAGE_NiagaraSprites);
				UMaterialExpressionConstant3Vector* Tint = Expression<UMaterialExpressionConstant3Vector>(M,-880,-90);
				Tint->Constant = FLinearColor(9.f,1.22f,.12f);
				Light->A.Connect(0,Tint);
				Light->B.Connect(0,Expression<UMaterialExpressionParticleColor>(M,-900,140));
				UMaterialExpressionSphereMask* Disc = Expression<UMaterialExpressionSphereMask>(M,-440,290);
				Disc->A.Connect(0,Expression<UMaterialExpressionTextureCoordinate>(M,-920,355));
				UMaterialExpressionConstant2Vector* Center = Expression<UMaterialExpressionConstant2Vector>(M,-920,540);
				Center->R = Center->G = .5f;
				Disc->B.Connect(0,Center);
				Disc->AttenuationRadius = .5f;
				Disc->HardnessPercent = 18.f;
				M->GetEditorOnlyData()->Opacity.Connect(0,Disc);
			}
			else
			{
				Light->A.Connect(0,Expression<UMaterialExpressionVertexColor>(M,-880,0));
				Light->ConstB = 3.25f;
			}
			M->GetEditorOnlyData()->EmissiveColor.Connect(0,Light);
		}
		M->PostEditChange();
		return SaveArt(M) ? M : nullptr;
	}

	bool MakeSparks(UMaterial* Material)
	{
		const FString Name(TEXT("NS_DariusSparks"));
		if (Existing<UNiagaraSystem>(Name))
		{
			return true;
		}
		UNiagaraSystem* Template = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Niagara/DefaultAssets/Templates/Systems/RadialBurst.RadialBurst"));
		if (!Template || !Material)
		{
			return false;
		}
		UNiagaraSystem* System = DuplicateObject<UNiagaraSystem>(Template, CreatePackage(*PathFor(Name)), *Name);
		System->SetFlags(AssetFlags);
		FAssetRegistryModule::AssetCreated(System);
		for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
		{
			if (FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData())
			{
				for (UNiagaraRendererProperties* Renderer : Data->GetRenderers())
				{
					if (UNiagaraSpriteRendererProperties* Sprite = Cast<UNiagaraSpriteRendererProperties>(Renderer))
					{
						Sprite->Material = Material;
					}
				}
			}
		}
		System->PostEditChange();
		System->RequestCompile(true);
		System->WaitForCompilationComplete(false,false);
		return SaveArt(System);
	}

	UObject* ReadFbx(const FString& Name, EFBXImportType Kind, USkeleton* Skeleton=nullptr)
	{
		const bool bSineva = Name.Contains(TEXT("_Sineva"));
		UObject* Prior = Existing<UObject>(Name);
		if (Prior && !bSineva)
		{
			return Prior;
		}
		const FString Folder = bSineva ? TEXT("SinevaClassic") : Name.Contains(TEXT("_MasterYi")) ? TEXT("MasterYiClassic") : TEXT("DariusClassic");
		const FString Directory = Name.Contains(TEXT("_Star_")) ? FString(TEXT("ArtSource/Monsters/StarDevourers/UE"))
			: FString(TEXT("ArtSource/Figurines")) / Folder / TEXT("Runtime/UE");
		const FString Source = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / Directory / (Name + TEXT(".fbx")));
		if (!FPaths::FileExists(Source))
		{
			return nullptr;
		}
		if (Prior)
		{
			// Preserve existing package references (level, montages and tower) on art refresh.
			if (!FReimportManager::Instance()->Reimport(Prior, false, false, Source, nullptr, INDEX_NONE, false, true))
			{
				return nullptr;
			}
			FAssetCompilingManager::Get().FinishAllCompilation();
			return Prior;
		}
		TStrongObjectPtr<UFbxFactory> Factory(NewObject<UFbxFactory>());
		UAssetImportTask* Task = NewObject<UAssetImportTask>(Factory.Get());
		Task->bAutomated = true;
		Task->Filename = Source;
		Task->DestinationName = Name;
		Task->DestinationPath = FPackageName::GetLongPackagePath(PathFor(Name));
		Factory->SetAssetImportTask(Task);
		Factory->SetDetectImportTypeOnImport(false);
		UFbxImportUI* Options = Factory->ImportUI;
		Options->bAutomatedImportShouldDetectType = false;
		Options->MeshTypeToImport = Options->OriginalImportType = Kind;
		Options->bImportAsSkeletal = Kind != FBXIT_StaticMesh;
		Options->bImportMesh = Kind != FBXIT_Animation;
		Options->bImportAnimations = Kind == FBXIT_Animation;
		Options->bCreatePhysicsAsset = false;
		Options->bImportMaterials = false;
		Options->bImportTextures = false;
		Options->Skeleton = Skeleton;
		Options->bOverrideFullName = true;
		Options->SkeletalMeshImportData->VertexColorImportOption = EVertexColorImportOption::Replace;
		Options->StaticMeshImportData->VertexColorImportOption = EVertexColorImportOption::Replace;
		Options->SkeletalMeshImportData->NormalImportMethod = FBXNIM_ImportNormals;
		Options->StaticMeshImportData->NormalImportMethod = FBXNIM_ImportNormals;
		Options->StaticMeshImportData->bCombineMeshes = true;
		Options->StaticMeshImportData->bGenerateLightmapUVs = false;
		Options->StaticMeshImportData->bAutoGenerateCollision = false;
		Options->AnimSequenceImportData->AnimationLength = FBXALIT_ExportedTime;
		Options->AnimSequenceImportData->bUseDefaultSampleRate = !bSineva;
		if (bSineva)
		{
			Options->SkeletalMeshImportData->bImportMorphTargets = Kind == FBXIT_SkeletalMesh;
			Options->AnimSequenceImportData->CustomSampleRate = 24;
		}
		Task->Options = Options;
		bool bCancelled = false;
		UClass* Type = Kind == FBXIT_StaticMesh ? UStaticMesh::StaticClass() :
			Kind == FBXIT_SkeletalMesh ? USkeletalMesh::StaticClass() : UAnimSequence::StaticClass();
		UObject* Object = Factory->ImportObject(Type, CreatePackage(*PathFor(Name)), *Name, AssetFlags, Source, nullptr, bCancelled);
		Factory->CleanUp();
		if (bCancelled || !Object)
		{
			return nullptr;
		}
		FAssetRegistryModule::AssetCreated(Object);
		FAssetCompilingManager::Get().FinishAllCompilation();
		return Object;
	}

	template<class T>
	T* GraphNode(UEdGraph* Graph, int32 X)
	{
		FGraphNodeCreator<T> Creator(*Graph);
		T* Node = Creator.CreateNode();
		Node->NodePosX = X;
		Creator.Finalize();
		return Node;
	}

	bool Link(UEdGraphNode* From, UEdGraphNode* To)
	{
		for (UEdGraphPin* Out : From->Pins)
		{
			if (Out->Direction == EGPD_Output)
			{
				for (UEdGraphPin* In : To->Pins)
				{
					if (In->Direction == EGPD_Input && From->GetSchema()->TryCreateConnection(Out,In))
					{
						return true;
					}
				}
			}
		}
		return false;
	}

	bool MakeGraph(USkeletalMesh* Mesh, const FString& Name = TEXT("ABP_Darius"), UAnimSequence* IdleSequence = nullptr)
	{
		if (UAnimBlueprint* Prior = Existing<UAnimBlueprint>(Name))
		{
			return Prior->GeneratedClass && Prior->Status != BS_Error;
		}
		UAnimBlueprintFactory* Factory = NewObject<UAnimBlueprintFactory>();
		Factory->TargetSkeleton = Mesh->GetSkeleton();
		Factory->PreviewSkeletalMesh = Mesh;
		Factory->ParentClass = UAnimInstance::StaticClass();
		UFactory* BaseFactory = Factory;
		UAnimBlueprint* BP = Cast<UAnimBlueprint>(BaseFactory->FactoryCreateNew(UAnimBlueprint::StaticClass(),
			CreatePackage(*PathFor(Name)), *Name, AssetFlags, nullptr, GWarn));
		if (!BP)
		{
			return false;
		}
		FAssetRegistryModule::AssetCreated(BP);
		for (UEdGraph* Graph : BP->FunctionGraphs)
		{
			TArray<UAnimGraphNode_Root*> Roots;
			Graph->GetNodesOfClass(Roots);
			if (Roots.IsEmpty())
			{
				continue;
			}
			UEdGraphNode* Idle = nullptr;
			if (IdleSequence)
			{
				UAnimGraphNode_SequencePlayer* Player = GraphNode<UAnimGraphNode_SequencePlayer>(Graph, -680);
				Player->Node.SetSequence(IdleSequence);
				Player->Node.SetLoopAnimation(true);
				Idle = Player;
			}
			else
			{
				Idle = GraphNode<UAnimGraphNode_LocalRefPose>(Graph, -650);
			}
			UAnimGraphNode_Slot* Slot = GraphNode<UAnimGraphNode_Slot>(Graph,-340);
			Slot->Node.SlotName = TEXT("DefaultSlot");
			if (!Link(Idle,Slot) || !Link(Slot,Roots[0]))
			{
				return false;
			}
			FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
			FKismetEditorUtilities::CompileBlueprint(BP);
			return BP->GeneratedClass && BP->Status != BS_Error && SaveArt(BP);
		}
		return false;
	}
}

FString UTDLabToolset::AssembleDarius()
{
	if (GEditor->PlayWorld || FApp::GetProjectName() != FString(TEXT("SimpleTD")))
	{
		return TEXT("Requires the SimpleTD editor outside PIE");
	}
	USkeletalMesh* Hero = Cast<USkeletalMesh>(ReadFbx(TEXT("SK_Darius_Classic"),FBXIT_SkeletalMesh));
	if (!Hero || !Hero->GetSkeleton())
	{
		return TEXT("Hero import failed");
	}
	USkeleton* Skeleton = Hero->GetSkeleton();
	UMaterial* Surface = MakeMaterial(TEXT("M_DariusVinyl"));
	if (!Surface || !CorrectPalette(Surface) || Hero->GetMaterials().IsEmpty())
	{
		return TEXT("Surface failed");
	}
	Hero->GetMaterials()[0].MaterialInterface = Surface;
	Hero->PostEditChange();
	FAssetCompilingManager::Get().FinishAllCompilation();
	if (!SaveArt(Skeleton) || !SaveArt(Hero))
	{
		return TEXT("Saving skeleton or character failed");
	}
	UStaticMesh* Plinth = Cast<UStaticMesh>(ReadFbx(TEXT("SM_SharedPlinth"), FBXIT_StaticMesh));
	if (!Plinth)
	{
		return TEXT("Plinth import failed");
	}
	Plinth->SetMaterial(0,Surface);
	if (!SaveArt(Plinth))
	{
		return TEXT("Plinth save failed");
	}
	for (const TCHAR* Name : Moves)
	{
		UAnimSequence* Anim = Cast<UAnimSequence>(ReadFbx(Name, FBXIT_Animation, Skeleton));
		if (!Anim || Anim->GetSkeleton() != Skeleton || !SaveArt(Anim))
		{
			return FString(TEXT("Animation failed ")) + Name;
		}
	}
	if (!MakeGraph(Hero))
	{
		return TEXT("Graph failed");
	}
	if (!MakeMaterial(TEXT("M_LabVinyl")) || !MakeMaterial(TEXT("M_DariusArc")) || !MakeSparks(MakeMaterial(TEXT("M_DariusSpark"))))
	{
		return TEXT("Effects failed");
	}
	FAssetCompilingManager::Get().FinishAllCompilation();
	if (!SaveArt(Skeleton))
	{
		return TEXT("Slot save failed");
	}
	return ImportBleedArt();
}

FString UTDLabToolset::ImportBleedArt()
{
	if (GEditor->PlayWorld || FString(FApp::GetProjectName()) != TEXT("SimpleTD"))
	{
		return TEXT("Requires the SimpleTD editor outside PIE");
	}
	UMaterial* Mark = MakeMaterial(TEXT("M_DariusMark"));
	if (!Mark)
	{
		return TEXT("Mark material failed");
	}
	for (const TCHAR* Name : {TEXT("SM_DariusBleed"), TEXT("SM_DariusCrest")})
	{
		UStaticMesh* Mesh = Cast<UStaticMesh>(ReadFbx(Name, FBXIT_StaticMesh));
		if (!Mesh)
		{
			return FString(TEXT("Import failed ")) + Name;
		}
		if (Mesh->GetMaterial(0) != Mark)
		{
			Mesh->SetMaterial(0,Mark);
			FAssetCompilingManager::Get().FinishAllCompilation();
			if (!SaveArt(Mesh))
			{
				return FString(TEXT("Save failed ")) + Name;
			}
		}
	}
	return InspectDarius();
}

FString UTDLabToolset::InspectDarius()
{
	FString State = InspectLab();
	if (USkeletalMesh* Hero = Existing<USkeletalMesh>(TEXT("SK_Darius_Classic")))
	{
		const FReferenceSkeleton& Rig = Hero->GetRefSkeleton();
		State += FString::Printf(TEXT(" | Mesh=%s H=%.1f Bones=%d Edge=%d Hook=%d Materials=%d"),
			*Hero->GetName(), Hero->GetBounds().BoxExtent.Z*2., Rig.GetNum(), Rig.FindBoneIndex(TEXT("fx_edge")),
			Rig.FindBoneIndex(TEXT("fx_hook")), Hero->GetMaterials().Num());
		for (const TCHAR* Name : Moves)
		{
			UAnimSequence* A = Existing<UAnimSequence>(Name);
			State += FString::Printf(TEXT(" %s=%.3f"), Name, A && A->GetSkeleton()==Hero->GetSkeleton() ? A->GetPlayLength() : -1.f);
		}
	}
	UAnimBlueprint* BP = Existing<UAnimBlueprint>(TEXT("ABP_Darius"));
	UNiagaraSystem* Sparks = Existing<UNiagaraSystem>(TEXT("NS_DariusSparks"));
	State += FString::Printf(TEXT(" | Compiled=%d Niagara=%d Plinth=%d Arc=%d"), BP && BP->GeneratedClass && BP->Status != BS_Error,
		Sparks ? Sparks->GetEmitterHandles().Num() : 0, Existing<UStaticMesh>(TEXT("SM_SharedPlinth")) != nullptr,
		Existing<UMaterial>(TEXT("M_DariusArc")) != nullptr);
	for (const TCHAR* Name : {TEXT("SM_DariusBleed"), TEXT("SM_DariusCrest")})
	{
		const UStaticMesh* Mesh = Existing<UStaticMesh>(Name);
		State += FString::Printf(TEXT(" %s=%s"), Name, *GetNameSafe(Mesh ? Mesh->GetMaterial(0) : nullptr));
	}
	return State;
}

FString UTDLabToolset::ImportStarDevourers()
{
	if (GEditor->PlayWorld || FApp::GetProjectName() != FString(TEXT("SimpleTD")))
	{
		return TEXT("Requires SimpleTD outside PIE");
	}
	UMaterial* Vinyl = Existing<UMaterial>(TEXT("M_DariusVinyl"));
	if (!Vinyl)
	{
		return TEXT("Missing vertex colour material");
	}

	FString Result;
	int32 Count = 0;
	for (const FString& Family : {FString(TEXT("Biped")), FString(TEXT("Quadruped"))})
	{
		const bool bBiped = Family == TEXT("Biped");
		USkeleton* Skeleton = nullptr;
		for (const bool bHeavy : {false, true})
		{
			const FString Model = bBiped ? (bHeavy ? TEXT("King") : TEXT("Imp")) : (bHeavy ? TEXT("Crystal") : TEXT("Runner"));
			const FString Name = TEXT("SK_Star_") + Model;
			const bool bNewMesh = !Existing<USkeletalMesh>(Name);
			USkeletalMesh* Mesh = Cast<USkeletalMesh>(ReadFbx(Name, FBXIT_SkeletalMesh, Skeleton));
			if (!Mesh || !Mesh->GetSkeleton() || (Skeleton && Mesh->GetSkeleton() != Skeleton) || Mesh->GetMaterials().Num() != 1)
			{
				return Result + TEXT(" Mesh or skeleton failed: ") + Name;
			}
			Skeleton = Mesh->GetSkeleton();
			if (bNewMesh)
			{
				Mesh->GetMaterials()[0].MaterialInterface = Vinyl;
				Mesh->PostEditChange();
				FAssetCompilingManager::Get().FinishAllCompilation();
				Skeleton->SetBoneTranslationRetargetingMode(0, EBoneTranslationRetargetingMode::AnimationRelative, true);
				if (!SaveArt(Skeleton) || !SaveArt(Mesh))
				{
					return TEXT("Saving failed: ") + Name;
				}
			}
			Result += FString::Printf(TEXT("%s %s %d bones, size=%s; "), *Model, *Skeleton->GetName(),
				Mesh->GetRefSkeleton().GetNum(), *Mesh->GetBounds().GetBox().GetSize().ToString());
			TArray<FString> Clips{TEXT("Move"), TEXT("Attack"), TEXT("KnockDown"), TEXT("DownLoop"), TEXT("GetUp"), TEXT("Death")};
			if (!bHeavy)
			{
				Clips.Append({TEXT("Idle"), TEXT("Airborne"), TEXT("Land"), TEXT("Stun"), TEXT("Hit")});
			}
			else if (bBiped)
			{
				Clips.Add(TEXT("Roar"));
			}
			for (const FString& Clip : Clips)
			{
				const FString Key = TEXT("A_Star_") + (bHeavy ? Model : Family) + TEXT("_") + Clip;
				const bool bNewClip = !Existing<UAnimSequence>(Key);
				UAnimSequence* Sequence = Cast<UAnimSequence>(ReadFbx(Key, FBXIT_Animation, Skeleton));
				if (!Sequence || Sequence->GetSkeleton() != Skeleton || Sequence->GetPlayLength() <= 0.f)
				{
					return Result + TEXT(" Animation failed: ") + Key;
				}
				if (bNewClip)
				{
					if (bHeavy)
					{
						Sequence->SetRetargetSourceAsset(Mesh);
						Sequence->UpdateRetargetSourceAssetData();
					}
					if (!SaveArt(Sequence))
					{
						return TEXT("Saving failed: ") + Key;
					}
				}
				++Count;
			}
		}
	}
	return Result + FString::Printf(TEXT("%d clips"), Count);
}

FString UTDLabToolset::CaptureLab(const FString& Shot)
{
	if (!GEditor->PlayWorld || Shot.IsEmpty() || Shot.Len() > 32 || FScreenshotRequest::IsScreenshotRequested())
	{
		return TEXT("Missing PIE, invalid label or busy");
	}
	for (const TCHAR C : Shot)
	{
		if (!FChar::IsAlnum(C))
		{
			return TEXT("Use an alphanumeric shot label");
		}
	}
	const FString File = FPaths::ConvertRelativePathToFull(FPaths::ScreenShotDir() / (TEXT("TD_") + Shot + TEXT(".png")));
	FScreenshotRequest::RequestScreenshot(File, Shot.StartsWith(TEXT("YiHUD")), false);
	return File;
}


namespace
{
	const TCHAR* YiMoves[] = { TEXT("Idle"), TEXT("Attack"), TEXT("P_DoubleStrike"), TEXT("Q_AlphaStrike"),
		TEXT("W_Meditate"), TEXT("E_WujuStyle"), TEXT("R_Highlander") };
	const TCHAR* YiImages[] = { TEXT("Portrait"), TEXT("P"), TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R") };

	FString YiSequence(const TCHAR* Move)
	{
		return FString(TEXT("A_MasterYi_")) + Move;
	}

	ATDMasterYiFigure* PreviewFigure()
	{
		if (GEditor->PlayWorld)
		{
			for (TActorIterator<ATDMasterYiFigure> It(GEditor->PlayWorld); It; ++It)
			{
				if (It->PreviewOverlay)
				{
					return *It;
				}
			}
		}
		return nullptr;
	}

	bool ImportYiImage(const FString& Name)
	{
		if (Existing<UTexture2D>(Name))
		{
			return true;
		}
		const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() /
			TEXT("ArtSource/Figurines/MasterYiClassic/Reference/UI") / (Name + TEXT(".png")));
		UTextureFactory* Factory = NewObject<UTextureFactory>();
		UTexture2D* Image = Cast<UTexture2D>(UFactory::StaticImportObject(UTexture2D::StaticClass(),
			CreatePackage(*PathFor(Name)), *Name, RF_Public | RF_Standalone, *File, nullptr, Factory));
		if (!Image)
		{
			return false;
		}
		Image->CompressionSettings = TC_EditorIcon;
		Image->LODGroup = TEXTUREGROUP_UI;
		Image->MipGenSettings = TMGS_NoMipmaps;
		Image->SRGB = true;
		Image->NeverStream = true;
		Image->PostEditChange();
		FAssetRegistryModule::AssetCreated(Image);
		return SaveArt(Image);
	}
}

FString UTDLabToolset::AssembleMasterYi()
{
	if (GEditor->PlayWorld || FString(FApp::GetProjectName()) != TEXT("SimpleTD"))
	{
		return TEXT("Use SimpleTD outside PIE");
	}
	USkeletalMesh* Hero = Cast<USkeletalMesh>(ReadFbx(TEXT("SK_MasterYi_Classic"), FBXIT_SkeletalMesh));
	if (!Hero || !Hero->GetSkeleton())
	{
		return TEXT("Yi mesh import failed");
	}
	USkeleton* Rig = Hero->GetSkeleton();
	UMaterial* Surface = MakeMaterial(TEXT("M_MasterYiVinyl"));
	UMaterial* Light = MakeMaterial(TEXT("M_MasterYiLight"));
	if (!Surface || !Light || !CorrectPalette(Surface) || Hero->GetMaterials().Num() != 1)
	{
		return TEXT("Yi palette failed");
	}
	Surface->TwoSided = true;
	Surface->PostEditChange();
	Hero->GetMaterials()[0].MaterialInterface = Surface;
	Hero->PostEditChange();
	FAssetCompilingManager::Get().FinishAllCompilation();
	if (!SaveArt(Surface) || !SaveArt(Rig) || !SaveArt(Hero))
	{
		return TEXT("Yi mesh save failed");
	}
	USkeletalMesh* Aura = Cast<USkeletalMesh>(ReadFbx(TEXT("SK_MasterYi_FX"), FBXIT_SkeletalMesh, Rig));
	if (!Aura || Aura->GetSkeleton() != Rig || Aura->GetMaterials().Num() != 1)
	{
		return TEXT("Yi FX binding failed");
	}
	Aura->GetMaterials()[0].MaterialInterface = Light;
	Aura->PostEditChange();
	FAssetCompilingManager::Get().FinishAllCompilation();
	if (!SaveArt(Aura))
	{
		return TEXT("Yi FX save failed");
	}
	TMap<FName, TObjectPtr<UAnimSequence>> Clips;
	for (const TCHAR* Move : YiMoves)
	{
		const FString Name = YiSequence(Move);
		UAnimSequence* Clip = Cast<UAnimSequence>(ReadFbx(Name, FBXIT_Animation, Rig));
		if (!Clip || Clip->GetSkeleton() != Rig || !SaveArt(Clip))
		{
			return TEXT("Yi animation failed: ") + Name;
		}
		FString Key(Move);
		int32 Separator;
		if (Key.FindChar(TEXT('_'), Separator))
		{
			Key.LeftInline(Separator);
		}
		Clips.Add(FName(*Key), Clip);
	}
	if (!MakeGraph(Hero, TEXT("ABP_MasterYi"), Clips.FindRef(TEXT("Idle"))) || !SaveArt(Rig))
	{
		return TEXT("Yi AnimGraph failed");
	}
	for (const TCHAR* Id : YiImages)
	{
		if (!ImportYiImage(FString(TEXT("T_MasterYi_")) + Id))
		{
			return FString(TEXT("Yi image failed: ")) + Id;
		}
	}
	const FString Name(TEXT("BP_MasterYi"));
	if (!Existing<UBlueprint>(Name))
	{
		UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(ATDMasterYiFigure::StaticClass(),
			CreatePackage(*PathFor(Name)), FName(*Name), BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
		if (!BP)
		{
			return TEXT("Actor blueprint failed");
		}
		FAssetRegistryModule::AssetCreated(BP);
		FKismetEditorUtilities::CompileBlueprint(BP);
		if (!BP->GeneratedClass || BP->Status == BS_Error)
		{
			return TEXT("Actor compile failed");
		}
		ATDMasterYiFigure* Defaults = BP->GeneratedClass->GetDefaultObject<ATDMasterYiFigure>();
		Defaults->Figure = Hero;
		Defaults->Effects = Aura;
		Defaults->AnimClass = Existing<UAnimBlueprint>(TEXT("ABP_MasterYi"))->GeneratedClass;
		Defaults->Plinth = Existing<UStaticMesh>(TEXT("SM_SharedPlinth"));
		Defaults->Actions = MoveTemp(Clips);
		if (!Defaults->Plinth || !SaveArt(BP))
		{
			return TEXT("Actor save failed");
		}
	}
	return InspectMasterYi();
}

FString UTDLabToolset::InspectMasterYi()
{
	FString Result = InspectLab();
	USkeletalMesh* Mesh = Existing<USkeletalMesh>(TEXT("SK_MasterYi_Classic"));
	USkeletalMesh* FXMesh = Existing<USkeletalMesh>(TEXT("SK_MasterYi_FX"));
	UAnimBlueprint* ABP = Existing<UAnimBlueprint>(TEXT("ABP_MasterYi"));
	UBlueprint* BP = Existing<UBlueprint>(TEXT("BP_MasterYi"));
	if (Mesh)
	{
		Result += FString::Printf(TEXT(" | Bones=%d H=%.1f FX=%d Graph=%d BP=%d"),
			Mesh->GetRefSkeleton().GetNum(), Mesh->GetBounds().BoxExtent.Z * 2.,
			FXMesh && FXMesh->GetSkeleton() == Mesh->GetSkeleton(), ABP && ABP->GeneratedClass && ABP->Status != BS_Error,
			BP && BP->GeneratedClass && BP->Status != BS_Error);
		if (BP && BP->GeneratedClass)
		{
			const ATDMasterYiFigure* CDO = BP->GeneratedClass->GetDefaultObject<ATDMasterYiFigure>();
			Result += FString::Printf(TEXT(" Defaults=%d/%d"), CDO->Figure && CDO->Plinth && CDO->Effects && CDO->AnimClass, CDO->Actions.Num());
		}
		for (const TCHAR* Move : YiMoves)
		{
			UAnimSequence* Action = Existing<UAnimSequence>(YiSequence(Move));
			Result += FString::Printf(TEXT(" %s=%.3f"), Move, Action && Action->GetSkeleton() == Mesh->GetSkeleton() ? Action->GetPlayLength() : -1.f);
		}
	}
	for (const TCHAR* Id : YiImages)
	{
		UTexture2D* Icon = Existing<UTexture2D>(FString(TEXT("T_MasterYi_")) + Id);
		Result += FString::Printf(TEXT(" UI_%s=%d"), Id, Icon && Icon->LODGroup == TEXTUREGROUP_UI ? Icon->Source.GetSizeX() : 0);
	}
	if (ATDMasterYiFigure* Figure = PreviewFigure())
	{
		Result += TEXT(" | ") + Figure->Describe();
	}
	return Result;
}

FString UTDLabToolset::PreviewMasterYi(const FString& Command)
{
	ATDMasterYiFigure* Figure = PreviewFigure();
	if (Figure && Command.Len() < 10 && Figure->Preview(FName(*Command)))
	{
		return TEXT("Playing ") + Command;
	}
	return TEXT("No stage or invalid command");
}

namespace
{
	UMaterial* SinevaFinish(bool bGlass)
	{
		const FString Name = bGlass ? TEXT("M_Sineva_Glass") : TEXT("M_Sineva_Ceramic");
		if (UMaterial* Prior = Existing<UMaterial>(Name))
		{
			return Prior;
		}
		UMaterial* M = NewObject<UMaterial>(CreatePackage(*PathFor(Name)), *Name, AssetFlags);
		FAssetRegistryModule::AssetCreated(M);
		M->PreEditChange(nullptr);
		M->SetMaterialUsage(MATUSAGE_SkeletalMesh);
		M->TwoSided = true;
		UMaterialExpressionVertexColor* Paint = Expression<UMaterialExpressionVertexColor>(M, -1000, 0);
		UMaterialExpressionPower* Linear = Expression<UMaterialExpressionPower>(M, -760, 0);
		Linear->Base.Connect(0, Paint);
		Linear->ConstExponent = 2.2f;
		if (bGlass)
		{
			M->BlendMode = BLEND_Translucent;
			M->SetShadingModel(MSM_Unlit);
			M->GetEditorOnlyData()->EmissiveColor.Connect(0, Linear);
			M->GetEditorOnlyData()->Opacity.Connect(4, Paint);
		}
		else
		{
			UMaterialExpressionScalarParameter* Pulse = Expression<UMaterialExpressionScalarParameter>(M, -940, 260);
			Pulse->ParameterName = TEXT("SN_Deployment");
			UMaterialExpressionLinearInterpolate* Tint = Expression<UMaterialExpressionLinearInterpolate>(M, -560, 350);
			UMaterialExpressionConstant3Vector* Scale = Expression<UMaterialExpressionConstant3Vector>(M, -920, 570);
			Scale->Constant = FLinearColor(.91f, 2.03f, 2.98f);
			Tint->ConstA = 1.f;
			Tint->B.Connect(0, Scale);
			Tint->Alpha.Connect(0, Pulse);
			UMaterialExpressionMultiply* Mix = Expression<UMaterialExpressionMultiply>(M, -360, 10);
			Mix->A.Connect(0, Linear);
			Mix->B.Connect(0, Tint);
			M->GetEditorOnlyData()->BaseColor.Connect(0, Mix);
			UMaterialExpressionMultiply* Fill = Expression<UMaterialExpressionMultiply>(M, -160, 200);
			Fill->A.Connect(0, Mix);
			Fill->ConstB = .52f;
			M->GetEditorOnlyData()->EmissiveColor.Connect(0, Fill);
		}
		M->PostEditChange();
		return SaveArt(M) ? M : nullptr;
	}

	const TCHAR* SinevaMotions[] = {
		TEXT("Showcase"), TEXT("Idle"), TEXT("BasicAttack"), TEXT("RearBlock"), TEXT("V"), TEXT("G"),
		TEXT("X_On"), TEXT("X_Up"), TEXT("X_Hold"), TEXT("X_Block"), TEXT("X_Bash"), TEXT("X_Down"),
		TEXT("X_Attack"), TEXT("X_V"), TEXT("X_G"), TEXT("X_Off"),
		TEXT("X_Bash_Attack"), TEXT("X_Block_Bash_Attack"), TEXT("X_V_Bash_Attack")
	};

	bool SetSinevaCurves(UAnimSequence* Clip, FName Packed, FName Clearance)
	{
		const FString File = FPaths::ProjectDir() / TEXT("ArtSource/Figurines/SinevaClassic/Runtime/UE") / (Clip->GetName() + TEXT(".csv"));
		TArray<FString> Rows;
		if (!FFileHelper::LoadFileToStringArray(Rows, *File) || Rows.Num() < 2 ||
			!FMath::IsNearlyEqual((Rows.Num() - 1) / 24.f, Clip->GetPlayLength(), .02f))
		{
			return false;
		}
		const FName Names[] = { Packed, Clearance, TEXT("SN_Deployment") };
		TArray<float> Times;
		TArray<float> Values[3];
		for (const FString& Row : Rows)
		{
			FString Fold, Lift;
			if (!Row.Split(TEXT(","), &Fold, &Lift))
			{
				return false;
			}
			Times.Add(Times.Num() / 24.f);
			Values[0].Add(FCString::Atof(*Fold));
			Values[1].Add(FCString::Atof(*Lift));
			Values[2].Add(1.f - Values[0].Last());
		}
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const FName Key = Names[Index];
			if (UAnimationBlueprintLibrary::DoesCurveExist(Clip, Key, ERawCurveTrackTypes::RCT_Float))
			{
				UAnimationBlueprintLibrary::RemoveCurve(Clip, Key, false);
			}
			UAnimationBlueprintLibrary::AddCurve(Clip, Key, ERawCurveTrackTypes::RCT_Float, false);
			UAnimationBlueprintLibrary::AddFloatCurveKeys(Clip, Key, Times, Values[Index]);
			Clip->GetSkeleton()->AccumulateCurveMetaData(Key, Index == 2, Index != 2);
		}
		return true;
	}
}

FString UTDLabToolset::AssembleSineva()
{
	if (GEditor->PlayWorld || FString(FApp::GetProjectName()) != TEXT("SimpleTD"))
	{
		return TEXT("Expected SimpleTD outside PIE");
	}
	USkeletalMesh* Mesh = Cast<USkeletalMesh>(ReadFbx(TEXT("SK_Sineva_Classic"), FBXIT_SkeletalMesh));
	if (!Mesh || !Mesh->GetSkeleton())
	{
		return TEXT("Sineva mesh import failed");
	}
	USkeleton* Rig = Mesh->GetSkeleton();
	FName Packed, Clearance;
	FString Targets;
	for (UMorphTarget* Morph : Mesh->GetMorphTargets())
	{
		Targets += TEXT(" ") + Morph->GetName();
		if (Morph->GetName().EndsWith(TEXT("Packed")))
		{
			Packed = Morph->GetFName();
		}
		if (Morph->GetName().EndsWith(TEXT("Clearance")))
		{
			Clearance = Morph->GetFName();
		}
	}
	if (Packed.IsNone() || Clearance.IsNone())
	{
		return TEXT("Missing shield morphs:") + Targets;
	}
	UMaterial* Paint = MakeMaterial(TEXT("M_SinevaVinyl"));
	if (!Paint || !CorrectPalette(Paint))
	{
		return TEXT("Failed to create Sineva palette");
	}
	const TMap<FName, UMaterial*> Finishes = {
		{TEXT("Vinyl"), Paint},
		{TEXT("Luminous"), MakeMaterial(TEXT("M_SinevaLight"))},
		{TEXT("Glass"), SinevaFinish(true)}, {TEXT("Shell"), SinevaFinish(false)}
	};
	if (Mesh->GetMaterials().Num() != Finishes.Num())
	{
		return FString::Printf(TEXT("Material slots %d"), Mesh->GetMaterials().Num());
	}
	for (FSkeletalMaterial& Part : Mesh->GetMaterials())
	{
		UMaterial* Material = Finishes.FindRef(Part.ImportedMaterialSlotName);
		if (!Material)
		{
			return TEXT("Missing finish ") + Part.ImportedMaterialSlotName.ToString();
		}
		Material->SetMaterialUsage(MATUSAGE_MorphTargets);
		if (!SaveArt(Material))
		{
			return TEXT("Could not persist Sineva material usage");
		}
		Part.MaterialInterface = Material;
	}
	// Ribbon flashes and the clear viewing pane should not project solid silhouettes.
	for (FSkeletalMeshLODModel& LOD : Mesh->GetImportedModel()->LODModels)
	{
		for (FSkelMeshSection& Section : LOD.Sections)
		{
			const FName Slot = Mesh->GetMaterials()[Section.MaterialIndex].ImportedMaterialSlotName;
			if (Slot == TEXT("Luminous") || Slot == TEXT("Glass"))
			{
				Section.bCastShadow = false;
				LOD.UserSectionsData.FindOrAdd(Section.OriginalDataSectionIndex).bCastShadow = false;
			}
		}
	}
	Mesh->InvalidateDeriveDataCacheGUID();
	Mesh->PostEditChange();
	FAssetCompilingManager::Get().FinishAllCompilation();
	if (!SaveArt(Rig) || !SaveArt(Mesh))
	{
		return TEXT("Failed to save Sineva mesh");
	}
	for (const TCHAR* Move : SinevaMotions)
	{
		const FString Name = FString(TEXT("A_Sineva_")) + Move;
		UAnimSequence* Clip = Cast<UAnimSequence>(ReadFbx(Name, FBXIT_Animation, Rig));
		if (!Clip || Clip->GetSkeleton() != Rig || !SetSinevaCurves(Clip, Packed, Clearance) || !SaveArt(Clip))
		{
			return FString::Printf(TEXT("Failed clip %s length %.4f"), *Name, Clip ? Clip->GetPlayLength() : 0.f);
		}
	}
	if (!SaveArt(Rig) || !MakeGraph(Mesh, TEXT("ABP_Sineva"), Existing<UAnimSequence>(TEXT("A_Sineva_Idle"))))
	{
		return TEXT("Sineva animation blueprint failed");
	}
	return InspectSineva();
}

FString UTDLabToolset::InspectSineva()
{
	FString State = InspectLab();
	if (USkeletalMesh* Mesh = Existing<USkeletalMesh>(TEXT("SK_Sineva_Classic")))
	{
		UAnimBlueprint* BP = Existing<UAnimBlueprint>(TEXT("ABP_Sineva"));
		State += FString::Printf(TEXT(" | Bones=%d Height=%.1f ABP=%d"), Mesh->GetRefSkeleton().GetNum(),
			2 * Mesh->GetBounds().BoxExtent.Z, BP && BP->GeneratedClass && BP->Status != BS_Error);
		for (UMorphTarget* Morph : Mesh->GetMorphTargets())
		{
			State += TEXT(" ") + Morph->GetName();
		}
		for (const TCHAR* Move : SinevaMotions)
		{
			UAnimSequence* Clip = Existing<UAnimSequence>(FString(TEXT("A_Sineva_")) + Move);
			if (Clip && Clip->GetSkeleton() == Mesh->GetSkeleton())
			{
				State += FString::Printf(TEXT(" %s=%.3f"), Move, Clip->GetPlayLength());
			}
		}
	}
	UWorld* World = GEditor->PlayWorld;
	if (!World)
	{
		World = GEditor->GetEditorWorldContext().World();
	}
	for (TActorIterator<ATDSinevaFigure> It(World); It; ++It)
	{
		USkeletalMeshComponent* Body = It->Figure;
		State += FString::Printf(TEXT(" | %s t=%.3f rate=%.1f Eye=%s"), *GetNameSafe(Body->GetSkeletalMeshAsset()),
			Body->GetPosition(), Body->GetPlayRate(), *Body->GetSocketLocation(TEXT("stage_eye")).ToCompactString());
		if (Body->GetAnimInstance() && Body->GetSkeletalMeshAsset())
		{
			for (UMorphTarget* Shape : Body->GetSkeletalMeshAsset()->GetMorphTargets())
			{
				State += FString::Printf(TEXT(" %s=%.3f"), *Shape->GetName(), Body->GetAnimInstance()->GetCurveValue(Shape->GetFName()));
			}
		}
	}
	return State;
}

FString UTDLabToolset::PreviewSineva(int32 Frame, bool bFreeze)
{
	if (!GEditor->PlayWorld || Frame < 1 || Frame > 697)
	{
		return TEXT("Requires Sineva PIE and a valid frame");
	}
	FString Result;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		UWorld* Play = Context.World();
		if (Context.WorldType != EWorldType::PIE || !Play)
		{
			continue;
		}
		for (TActorIterator<ATDSinevaFigure> It(Play); It; ++It)
		{
			It->ShowFrame(Frame, bFreeze);
			APlayerController* PC = Play->GetFirstPlayerController();
			Result += FString::Printf(TEXT(" %s=%s"), *Play->GetName(), *GetNameSafe(PC ? PC->GetViewTarget() : nullptr));
		}
	}
	return Result;
}

namespace
{
	bool BindFigureInput(UAnimGraphNode_Base* Node, FName PinName, FName Member, int32 Y)
	{
		UEdGraphPin* Pin = Node->FindPin(PinName, EGPD_Input);
		if (!Pin)
		{
			return false;
		}
		FGraphNodeCreator<UK2Node_VariableGet> Creator(*Node->GetGraph());
		UK2Node_VariableGet* Getter = Creator.CreateNode();
		Getter->VariableReference.SetSelfMember(Member);
		Getter->NodePosX = Node->NodePosX - 300;
		Getter->NodePosY = Y;
		Creator.Finalize();
		UEdGraphPin* Value = Getter->FindPin(Member, EGPD_Output);
		return Value && Node->GetSchema()->TryCreateConnection(Value, Pin);
	}

	bool BindStance(UEdGraph* Graph)
	{
		TArray<UAnimGraphNode_SequencePlayer*> Players;
		Graph->GetNodesOfClass(Players);
		if (Players.Num() != 1)
		{
			return false;
		}
		UAnimGraphNode_SequencePlayer* Player = Players[0];
		const UEdGraphPin* Previous = Player->FindPin(TEXT("Sequence"), EGPD_Input);
		if (Previous && !Previous->LinkedTo.IsEmpty())
		{
			return Previous->LinkedTo[0]->PinName == TEXT("StanceSequence");
		}
		Player->Modify();
		for (FOptionalPinFromProperty& Pin : Player->ShowPinForProperties)
		{
			if (Pin.PropertyName == TEXT("Sequence"))
			{
				Pin.bShowPin = true;
			}
		}
		Player->ReconstructNode();
		return BindFigureInput(Player, TEXT("Sequence"), TEXT("StanceSequence"), 30);
	}

	bool SetFigureGraph(UAnimBlueprint* BP)
	{
		for (UEdGraph* Graph : BP->FunctionGraphs)
		{
			TArray<UAnimGraphNode_Root*> Roots;
			Graph->GetNodesOfClass(Roots);
			if (Roots.Num() != 1)
			{
				continue;
			}
			TArray<UAnimGraphNode_Slot*> Slots;
			TArray<UAnimGraphNode_TwoWayBlend*> Blends;
			Graph->GetNodesOfClass(Slots);
			Graph->GetNodesOfClass(Blends);
			if (!Blends.IsEmpty())
			{
				if (BP->ParentClass != UTDSinevaAnimInstance::StaticClass() || Blends.Num() != 1 || !BindStance(Graph))
				{
					return false;
				}
				FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
				FKismetEditorUtilities::CompileBlueprint(BP);
				return BP->GeneratedClass && BP->Status != BS_Error;
			}
			if (Slots.Num() != 1 || Slots[0]->Node.SlotName != TEXT("DefaultSlot"))
			{
				return false;
			}
			BP->Modify();
			BP->ParentClass = UTDSinevaAnimInstance::StaticClass();
			FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
			Graph->Modify();
			UAnimGraphNode_SequenceEvaluator* Evaluator = GraphNode<UAnimGraphNode_SequenceEvaluator>(Graph, -360);
			Evaluator->NodePosY = 300;
			for (FOptionalPinFromProperty& Pin : Evaluator->ShowPinForProperties)
			{
				if (Pin.PropertyName == TEXT("Sequence"))
				{
					Pin.bShowPin = true;
				}
			}
			Evaluator->ReconstructNode();
			UAnimGraphNode_TwoWayBlend* Blend = GraphNode<UAnimGraphNode_TwoWayBlend>(Graph, 130);
			Blend->NodePosY = 80;
			Roots[0]->NodePosX = 500;
			if (!BindStance(Graph) || !BindFigureInput(Evaluator, TEXT("Sequence"), TEXT("DisplaySequence"), 320) ||
				!BindFigureInput(Evaluator, TEXT("ExplicitTime"), TEXT("DisplaySeconds"), 420) ||
				!BindFigureInput(Blend, TEXT("Alpha"), TEXT("DisplayWeight"), 590))
			{
				return false;
			}
			// A supplies the active stance underneath the GAS slot. B contains only the cosmetic figure poses.
			auto ConnectPose = [Blend](UEdGraphNode* Source, FName PinName)
			{
				UEdGraphPin* Input = Blend->FindPin(PinName, EGPD_Input);
				for (UEdGraphPin* Pin : Source->Pins)
				{
					if (Input && Pin->Direction == EGPD_Output)
					{
						return Blend->GetSchema()->TryCreateConnection(Pin, Input);
					}
				}
				return false;
			};
			Roots[0]->BreakAllNodeLinks();
			if (!ConnectPose(Slots[0], TEXT("A")) || !ConnectPose(Evaluator, TEXT("B")) || !Link(Blend, Roots[0]))
			{
				return false;
			}
			FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
			FKismetEditorUtilities::CompileBlueprint(BP);
			return BP->GeneratedClass && BP->Status != BS_Error;
		}
		return false;
	}
}

FString UTDLabToolset::BindSineva()
{
	if (GEditor->PlayWorld || FString(FApp::GetProjectName()) != TEXT("SimpleTD"))
	{
		return TEXT("Requires SimpleTD outside PIE");
	}
	const FString AbilityPath = TEXT("/Game/Sineva/GAS/GA_Sineva_Attack");
	const FString AlternatePath = TEXT("/Game/Sineva/Montages/AM_Sineva_X_Attack");
	UBlueprint* Ability = LoadObject<UBlueprint>(nullptr, *AbilityPath);
	UAnimBlueprint* BP = Existing<UAnimBlueprint>(TEXT("ABP_Sineva"));
	if (!Ability || !Ability->GeneratedClass || !Ability->GeneratedClass->IsChildOf(UTDGA_Attack::StaticClass()) || !BP)
	{
		return TEXT("Missing Sineva attack or animation blueprint");
	}
	TMap<FName, TObjectPtr<UAnimSequence>> Library;
	for (const TCHAR* Move : SinevaMotions)
	{
		if (FCString::Strcmp(Move, TEXT("Showcase")) == 0)
		{
			continue;
		}
		UAnimSequence* Sequence = Existing<UAnimSequence>(FString(TEXT("A_Sineva_")) + Move);
		if (!Sequence || Sequence->GetSkeleton() != BP->TargetSkeleton)
		{
			return FString(TEXT("Missing or incompatible clip ")) + Move;
		}
		Library.Add(FName(Move), Sequence);
	}
	const FString Timing = CreateAbilityMontage(TEXT("/Game/Sineva/A_Sineva_X_Attack"), AlternatePath, .5f, 26.f / 24.f);
	UAnimMontage* Alternate = LoadObject<UAnimMontage>(nullptr, *AlternatePath);
	if (!Alternate || Alternate->GetSkeleton() != BP->TargetSkeleton)
	{
		return Timing;
	}
	if (!SetFigureGraph(BP))
	{
		return TEXT("Could not wire Sineva AnimGraph");
	}
	UTDSinevaAnimInstance* Anim = Cast<UTDSinevaAnimInstance>(BP->GeneratedClass->GetDefaultObject());
	if (!Anim)
	{
		return TEXT("Unexpected Sineva AnimInstance type");
	}
	Anim->Modify();
	Anim->Motions = Library;
	Anim->PostEditChange();
	FKismetEditorUtilities::CompileBlueprint(BP);
	if (BP->Status == BS_Error || !SaveArt(BP))
	{
		return TEXT("Could not save Sineva AnimGraph");
	}
	UTDGA_Attack* Attack = Ability->GeneratedClass->GetDefaultObject<UTDGA_Attack>();
	Attack->Modify();
	Attack->AlternateStatus = TDSineva::Armored;
	Attack->AlternateMontage = Alternate;
	Attack->PostEditChange();
	FKismetEditorUtilities::CompileBlueprint(Ability);
	if (Ability->Status == BS_Error || !SaveArt(Ability, AbilityPath))
	{
		return TEXT("Could not save Sineva attack");
	}
	return FString::Printf(TEXT("Bound %d clips | %s"), BP->GeneratedClass->GetDefaultObject<UTDSinevaAnimInstance>()->Motions.Num(), *Timing);
}

FString UTDLabToolset::TestSineva()
{
	if (GEditor->PlayWorld || !GEngine || FString(FApp::GetProjectName()) != TEXT("SimpleTD"))
	{
		return TEXT("Requires SimpleTD outside PIE");
	}
	GEngine->Exec(GEditor->GetEditorWorldContext().World(), TEXT("Automation RunTests SimpleTD.Combat.Sineva"));
	return TEXT("Requested SimpleTD.Combat.Sineva");
}
