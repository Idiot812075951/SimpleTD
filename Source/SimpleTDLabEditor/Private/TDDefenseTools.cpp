#include "TDLabToolset.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Combat/TDCombatComponent.h"
#include "Combat/TDEffects.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "Components/Overlay.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Defense/TDCubeEnemy.h"
#include "Defense/TDDefenseMode.h"
#include "Defense/TDDefenseTower.h"
#include "Editor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Factories/TextureFactory.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "Hero/TDHeroSkills.h"
#include "Hero/TDSinevaAnimInstance.h"
#include "LevelEditorSubsystem.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/PackageName.h"
#include "UI/TDRunPanel.h"
#include "UI/TDHeroSelectPanel.h"
#include "Defense/TDDefenseController.h"
#include "UObject/SavePackage.h"

FString BuildDefensePanel();

namespace
{
	const TCHAR* IconNames[] = {TEXT("T_Darius_Passive"), TEXT("T_Darius_Q"), TEXT("T_Darius_W"), TEXT("T_Darius_E"), TEXT("T_Darius_R")};

	FString IconPath(const TCHAR* Name)
	{
		return FString(TEXT("/Game/Darius/Icons/")) + Name;
	}

	bool SaveNew(UObject* Asset)
	{
		UPackage* Package = Asset->GetOutermost();
		FAssetRegistryModule::AssetCreated(Asset);
		Asset->MarkPackageDirty();
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		return UPackage::SavePackage(Package, Asset, *File, Args);
	}

	UMaterialInterface* Surface(const TCHAR* Name, FLinearColor Color)
	{
		const FString Path = FString(TEXT("/Game/Defense/")) + Name;
		if (FPackageName::DoesPackageExist(Path))
		{
			return LoadObject<UMaterialInterface>(nullptr, *(Path + TEXT(".") + Name));
		}
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Darius/M_LabVinyl.M_LabVinyl"));
		if (!Base)
		{
			return nullptr;
		}
		UMaterialInstanceConstant* Material = NewObject<UMaterialInstanceConstant>(CreatePackage(*Path), Name, RF_Public | RF_Standalone);
		Material->SetParentEditorOnly(Base);
		Material->SetVectorParameterValueEditorOnly(TEXT("Color"), Color);
		Material->PostEditChange();
		return SaveNew(Material) ? Material : nullptr;
	}

	UTDRunPanel* PanelFor(UWorld* World)
	{
		TArray<UUserWidget*> Widgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, UTDRunPanel::StaticClass(), true);
		return Widgets.IsEmpty() ? nullptr : Cast<UTDRunPanel>(Widgets[0]);
	}
}

FString UTDLabToolset::ImportSkillIcons()
{
	for (const TCHAR* Name : IconNames)
	{
		const FString Path = IconPath(Name);
		if (FPackageName::DoesPackageExist(Path))
		{
			continue;
		}
		const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("ArtSource/Darius/Icons") / (FString(Name) + TEXT(".png")));
		UTextureFactory* Factory = NewObject<UTextureFactory>();
		UTexture2D* Icon = Cast<UTexture2D>(UFactory::StaticImportObject(UTexture2D::StaticClass(), CreatePackage(*Path),
			Name, RF_Public | RF_Standalone, *File, nullptr, Factory));
		if (!Icon)
		{
			return TEXT("Import failed: ") + File;
		}
		Icon->CompressionSettings = TC_EditorIcon;
		Icon->LODGroup = TEXTUREGROUP_UI;
		Icon->MipGenSettings = TMGS_NoMipmaps;
		Icon->SRGB = true;
		Icon->NeverStream = true;
		Icon->PostEditChange();
		if (!SaveNew(Icon))
		{
			return TEXT("Save failed: ") + Path;
		}
	}
	return InspectSkillIcons();
}

FString UTDLabToolset::InspectSkillIcons()
{
	FString Result;
	for (const TCHAR* Name : IconNames)
	{
		const FString Path = IconPath(Name);
		if (!FPackageName::DoesPackageExist(Path))
		{
			Result += Path + TEXT(" MISSING ");
			continue;
		}
		UTexture2D* Icon = LoadObject<UTexture2D>(nullptr, *(Path + TEXT(".") + Name));
		if (!Icon)
		{
			return TEXT("Not a Texture2D: ") + Path;
		}
		Result += FString::Printf(TEXT("%s %s %dx%d UI=%d sRGB=%d Saved=%d\n"), *Path, *Icon->GetClass()->GetName(),
			Icon->Source.GetSizeX(), Icon->Source.GetSizeY(), Icon->LODGroup == TEXTUREGROUP_UI && Icon->CompressionSettings == TC_EditorIcon,
			int32(Icon->SRGB), !Icon->GetOutermost()->IsDirty());
	}
	return Result;
}

FString UTDLabToolset::CreateDefense()
{
	const FString Path = TEXT("/Game/Maps/L_Defense");
	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (!World || GEditor->PlayWorld || World->GetOutermost()->IsDirty())
	{
		return TEXT("Active PIE or unsaved level");
	}
	const FString PanelResult = BuildDefensePanel();
	if (PanelResult != TEXT("OK"))
	{
		return PanelResult;
	}
	ULevelEditorSubsystem* Levels = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>();
	if (FPackageName::DoesPackageExist(Path))
	{
		return TEXT("Existing level preserved. ") + InspectLab();
	}
	if (!Levels || !Levels->NewLevel(Path, false))
	{
		return TEXT("New level failed");
	}
	World = GEditor->GetEditorWorldContext().World();
	AWorldSettings* Settings = World->GetWorldSettings();
	Settings->Modify();
	Settings->DefaultGameMode = ATDDefenseMode::StaticClass();
	Settings->MarkPackageDirty();
	World->SpawnActor<APlayerStart>(FVector(0, 0, 0), FRotator::ZeroRotator);
	ADirectionalLight* Light = World->SpawnActor<ADirectionalLight>();
	Light->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Light->SetActorRotation(FRotator(-58, 40, 0));
	Light->GetLightComponent()->SetIntensity(3.6f);

	UStaticMesh* Disc = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* Floor = Surface(TEXT("MI_Slate"), FLinearColor(.068f,.094f,.132f));
	UMaterialInterface* Rim = Surface(TEXT("MI_Brass"), FLinearColor(.46f,.28f,.104f));
	UMaterialInterface* Ground = Surface(TEXT("MI_Stone"), FLinearColor(.121f,.161f,.218f));
	if (!Disc || !Floor || !Rim || !Ground)
	{
		return TEXT("Missing arena surface");
	}
	auto Layer = [&](const TCHAR* Name, double Radius, double Top, UMaterialInterface* Material)
	{
		AStaticMeshActor* Plate = World->SpawnActor<AStaticMeshActor>(FVector(0, 0, Top - 10.), FRotator::ZeroRotator);
		Plate->SetActorLabel(Name);
		UStaticMeshComponent* Body = Plate->GetStaticMeshComponent();
		Body->SetStaticMesh(Disc);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Body->SetMaterial(0, Material);
		Plate->SetActorScale3D(FVector(Radius / 50., Radius / 50., .2));
	};
	Layer(TEXT("Outer field"), 4500., -12., Floor);
	Layer(TEXT("Boundary"), 739., -7., Rim);
	Layer(TEXT("Arena"), 730., -4., Ground);
	Layer(TEXT("Inner ring"), 328., -2., Rim);
	Layer(TEXT("Tower pad"), 324., 0., Floor);
	return Levels->SaveCurrentLevel() ? InspectLab() : TEXT("Level save failed");
}

namespace
{
	bool IsDefenseSession(UWorld* World)
	{
		return World && (World->GetAuthGameMode<ATDDefenseMode>() ||
			(World->GetNetMode() == NM_Client && World->GetMapName().EndsWith(TEXT("L_Defense"))));
	}

	FString TowerAnimation(ATDDefenseTower& Tower)
	{
		USkeletalMeshComponent* Mesh = Tower.FindComponentByClass<USkeletalMeshComponent>();
		UAnimInstance* Anim = Mesh ? Mesh->GetAnimInstance() : nullptr;
		UAnimMontage* Montage = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
		const UTDSinevaAnimInstance* Pose = Cast<UTDSinevaAnimInstance>(Anim);
		const FString Overlay = Pose ? FString::Printf(TEXT("Pose=%s sec=%.2f weight=%.2f shield=%.2f "),
			*GetNameSafe(Pose->DisplaySequence.Get()), Pose->DisplaySeconds, Pose->DisplayWeight, Anim->GetCurveValue(TEXT("SN_Deployment"))) : FString();
		return Overlay + FString::Printf(TEXT("Yaw=%.1f Mesh=%.1f XY=%.0f,%.0f "), Tower.GetActorRotation().Yaw,
			Mesh ? Mesh->GetComponentRotation().Yaw : 0., Tower.GetActorLocation().X, Tower.GetActorLocation().Y)
			+ FString::Printf(TEXT("Hero=%s Montage=%s t=%.3f Casting=%d "), *Tower.GetClass()->GetName(), *GetNameSafe(Montage),
			Montage ? Anim->Montage_GetPosition(Montage) : 0.f, Tower.GetCombat()->IsBusy());
	}
}

FString UTDLabToolset::InspectDefense()
{
	UWorld* World = GEditor->PlayWorld;
	if (!IsDefenseSession(World))
	{
		return TEXT("No defense session");
	}
	FString Result;
	for (TActorIterator<ATDDefenseTower> It(World); It; ++It)
	{
		Result += TowerAnimation(**It);
		Result += FString::Printf(TEXT("HP=%.0f Gold=%d Kills=%d Auto=%d AD=%.0f Level=%d CanBuy=%d "),
			It->GetCombat()->GetVitals().Health, It->GetGold(), It->GetKills(), It->IsAutomatic(), It->Value(2), It->Level(2), It->CanBuy(2));
	}
	if (UTDRunPanel* Panel = PanelFor(World))
	{
		for (FName Label : {FName(TEXT("Switch_1")), FName(TEXT("Switch_2")), FName(TEXT("Switch_3")), FName(TEXT("Switch_4")), FName(TEXT("WalletText")), FName(TEXT("VitalTextBlock")), FName(TEXT("Value_2")), FName(TEXT("Level_2")), FName(TEXT("Price_2"))})
		{
			if (UTextBlock* Text = Cast<UTextBlock>(Panel->GetWidgetFromName(Label)))
			{
				Result += Text->GetText().ToString() + TEXT(" | ");
			}
		}
	}
	if (UTDRunPanel* Panel = PanelFor(World))
	{
		for (int32 Index = 0; Index < UTDRunPanel::RowsPerPage; ++Index)
		{
			const FName Name(*FString::Printf(TEXT("Stat_%d"), Index));
			if (UTextBlock* Label = Cast<UTextBlock>(Panel->GetWidgetFromName(Name)))
			{
				Result += Label->GetText().ToString() + TEXT(" ");
			}
		}
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const FName MaskName(*FString::Printf(TEXT("Shade_%d"), Index));
			const FName LabelName(*FString::Printf(TEXT("Timer_%d"), Index));
			const UImage* Image = Cast<UImage>(Panel->GetWidgetFromName(MaskName));
			const UTextBlock* Label = Cast<UTextBlock>(Panel->GetWidgetFromName(LabelName));
			UMaterialInstanceDynamic* Instance = Image ? Cast<UMaterialInstanceDynamic>(Image->GetBrush().GetResourceObject()) : nullptr;
			if (Instance && Label)
			{
				Result += FString::Printf(TEXT("CD%d=(%s %.2f) "), Index, *Label->GetText().ToString(),
					Instance->K2_GetScalarParameterValue(TEXT("Remaining")));
			}
		}
	}
	// Inspect local presentation and authoritative combat in single-process network PIE.
	Result += TEXT(" Local:");
	for (TActorIterator<ATDCubeEnemy> It(World); It; ++It)
	{
		USkeletalMeshComponent* Mesh = It->FindComponentByClass<USkeletalMeshComponent>();
		UAnimSingleNodeInstance* Anim = Mesh ? Mesh->GetSingleNodeInstance() : nullptr;
		Result += FString::Printf(TEXT(" %s %s@%.2f"), *GetNameSafe(Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr),
			*GetNameSafe(Anim ? Anim->GetAnimationAsset() : nullptr), Anim ? Anim->GetCurrentTime() : 0.f);
	}
	if (World->GetNetMode() == NM_Client)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::PIE && Context.World() && Context.World()->GetAuthGameMode<ATDDefenseMode>())
			{
				World = Context.World();
				Result += TEXT(" Server ");
				for (TActorIterator<ATDDefenseTower> It(World); It; ++It)
				{
					Result += TowerAnimation(**It);
				}
				break;
			}
		}
	}
	int32 Count = 0;
	for (TActorIterator<ATDCubeEnemy> It(World); It; ++It)
	{
		if (!It->GetCombat()->IsAlive())
		{
			continue;
		}
		++Count;
		if (Count <= 5)
		{
			UTDCombatComponent* Unit = It->GetCombat();
			Result += FString::Printf(TEXT("[rank=%d bleed=%d HP=%.0f range=%.0f Z=%.0f windup=%d blocks=%d%d%d]"),
				static_cast<int32>(Unit->GetRank()), Unit->GetStacks(TDStatus::Bleed), Unit->GetVitals().Health,
				It->GetActorLocation().Size2D(), It->GetActorLocation().Z, It->IsWindingUp(),
				Unit->HasStatus(TDCombat::BlockMovement), Unit->HasStatus(TDCombat::BlockAttacks), Unit->HasStatus(TDCombat::BlockAbilities));
		}
	}
	return Result + FString::Printf(TEXT(" AliveGroup=%d"), Count);
}

FString UTDLabToolset::TestDefense(const FString& Command)
{
	UWorld* World = GEditor->PlayWorld;
	if (!IsDefenseSession(World))
	{
		return TEXT("No defense session");
	}
	if (Command.StartsWith(TEXT("Buy_")) || Command.StartsWith(TEXT("Group_")) || Command.StartsWith(TEXT("Auto_")) || Command == TEXT("ModeButton"))
	{
		UTDRunPanel* Panel = PanelFor(World);
		UButton* Button = Panel ? Cast<UButton>(Panel->GetWidgetFromName(FName(*Command))) : nullptr;
		if (!Button || !Button->GetIsEnabled())
		{
			return TEXT("No enabled button: ") + InspectDefense();
		}
		Button->OnClicked.Broadcast();
	}
	else if (Command.StartsWith(TEXT("Key_")) || Command == TEXT("Bindings"))
	{
		auto* PC = Cast<ATDDefenseController>(World->GetFirstPlayerController());
		auto* Input = PC ? Cast<UEnhancedInputComponent>(PC->InputComponent) : nullptr;
		auto* Local = PC ? PC->GetLocalPlayer() : nullptr;
		auto* Subsystem = Local ? Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
		if (!Input || !Subsystem || !PC->GetPawn<ATDDefenseTower>())
		{
			return TEXT("No local defense input");
		}
		const bool bInspect = Command == TEXT("Bindings");
		const FKey Key(bInspect ? NAME_None : FName(*Command.Mid(4)));
		FString Report;
		for (const auto& Binding : Input->GetActionEventBindings())
		{
			const UInputAction* Action = Binding->GetAction();
			if (!Action)
			{
				continue;
			}
			for (const FKey& Bound : Subsystem->QueryKeysMappedToAction(Action))
			{
				if (bInspect)
				{
					Report += FString::Printf(TEXT("%s=%s "), *Bound.ToString(), *Action->GetName());
				}
				else if (Bound == Key)
				{
					Subsystem->InjectInputForAction(Action, FInputActionValue(true), {}, {});
					return FString::Printf(TEXT("Injected %s"), *Action->GetName());
				}
			}
		}
		return bInspect ? Report : TEXT("Missing gameplay key binding");
	}
	else if (Command.Len() <= 6)
	{
		for (TActorIterator<ATDDefenseTower> It(World); It; ++It)
		{
			if (!It->IsLocallyControlled())
			{
				continue;
			}
			It->Command(Command == TEXT("T") ? FName(TEXT("ToggleAttack")) :
				Command == TEXT("Enter") ? FName(TEXT("Restart")) : FName(*Command));
			break;
		}
	}
	return InspectDefense();
}

FString UTDLabToolset::InspectSkillTip(int32 Index)
{
	UWorld* World = GEditor->PlayWorld;
	auto* Panel = World ? PanelFor(World) : nullptr;
	if (!Panel || Index < -1 || Index >= 5)
	{
		return TEXT("Expected a defense panel and index -1 to 4");
	}
	const int32 ButtonIndex = FMath::Max(0, Index);
	auto* Button = Cast<UButton>(Panel->GetWidgetFromName(*FString::Printf(TEXT("Auto_%d"), ButtonIndex)));
	auto* Tip = Panel->GetWidgetFromName(TEXT("SkillTip"));
	auto* Avatar = Cast<UImage>(Panel->GetWidgetFromName(TEXT("PortraitImage")));
	auto* Shade = Panel->GetWidgetFromName(*FString::Printf(TEXT("Shade_%d"), ButtonIndex));
	auto* Stack = Shade ? Cast<UOverlay>(Shade->GetParent()) : nullptr;
	auto* Icon = Stack ? Cast<UImage>(Stack->GetChildAt(0)) : nullptr;
	if (!Button || !Tip || !Avatar || !Icon)
	{
		return TEXT("Missing HUD controls");
	}
	if (Index == -1)
	{
		Button->OnUnhovered.Broadcast();
	}
	else
	{
		Button->OnHovered.Broadcast();
	}
	Panel->ForceLayoutPrepass();
	FString Result = FString::Printf(TEXT("%s %s Visible=%d W=%.0f H=%.0f"),
		*GetNameSafe(Avatar->GetBrush().GetResourceObject()), *GetNameSafe(Icon->GetBrush().GetResourceObject()),
		Tip->GetVisibility() == ESlateVisibility::HitTestInvisible, Tip->GetDesiredSize().X, Tip->GetDesiredSize().Y);
	for (const TCHAR* Key : {TEXT("HeroLabel"), TEXT("TipName"), TEXT("TipMeta"), TEXT("TipDescription"), TEXT("TipControls")})
	{
		if (auto* Label = Cast<UTextBlock>(Panel->GetWidgetFromName(Key)))
		{
			Result += TEXT(" | ") + Label->GetText().ToString();
		}
	}
	return Result;
}

FString UTDLabToolset::InspectHeroAxes()
{
	FString Report;
	for (const FTDHeroEntry& Entry : ATDDefenseMode::GetRoster())
	{
		UClass* Class = Entry.Tower.LoadSynchronous();
		if (!Class)
		{
			continue;
		}
		auto* Tower = Class->GetDefaultObject<ATDDefenseTower>();
		auto* Field = FindFProperty<FSoftObjectProperty>(Class, TEXT("HeroMesh"));
		auto* Mesh = Cast<USkeletalMesh>(Field->ContainerPtrToValuePtr<TSoftObjectPtr<USkeletalMesh>>(Tower)->LoadSynchronous());
		if (!Mesh)
		{
			continue;
		}
		const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
		Report += FString::Printf(TEXT("\n%s yaw=%.1f"), *Mesh->GetName(),
			FindFProperty<FFloatProperty>(Class, TEXT("VisualYaw"))->GetPropertyValue_InContainer(Tower));
		for (const TCHAR* Bone : {TEXT("thigh_r"), TEXT("thigh_l"), TEXT("cap_r"), TEXT("cap_l"), TEXT("hand_r"),
			TEXT("hand_l"), TEXT("head"), TEXT("foot_r"), TEXT("ball_r"), TEXT("fx_tip"), TEXT("muzzle")})
		{
			const int32 Index = Ref.FindBoneIndex(Bone);
			if (Index != INDEX_NONE)
			{
				Report += FString::Printf(TEXT(" %s=%s"), Bone, *Ref.GetBoneAbsoluteTransform(Index).GetLocation().ToCompactString());
			}
		}
	}
	return Report;
}

FString UTDLabToolset::TestHeroSelection(const FString& Control, int32 ClientIndex)
{
	FString Report;
	int32 Client = 0;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		UWorld* World = Context.World();
		if (!World || Context.WorldType != EWorldType::PIE || !IsDefenseSession(World))
		{
			continue;
		}
		int32 Enemies = 0;
		for (TActorIterator<ATDCubeEnemy> It(World); It; ++It)
		{
			++Enemies;
		}
		Report += FString::Printf(TEXT(" %s Enemies=%d "), World->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Authority"), Enemies);
		for (TActorIterator<ATDDefenseTower> It(World); It; ++It)
		{
			Report += TowerAnimation(**It);
		}
		TArray<UUserWidget*> Screens;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Screens, UTDHeroSelectPanel::StaticClass(), true);
		for (TActorIterator<ATDDefenseController> It(World); It; ++It)
		{
			if (!It->IsLocalController())
			{
				continue;
			}
			const int32 Number = Client++;
			Report += FString::Printf(TEXT("P%d Choosing=%d Pawn=%s "), Number, It->IsChoosingHero(), *GetNameSafe(It->GetPawn()));
			for (UUserWidget* Screen : Screens)
			{
				if (Screen->GetOwningPlayer() != *It)
				{
					continue;
				}
				if (!Control.IsEmpty() && Number == ClientIndex)
				{
					UButton* Button = Cast<UButton>(Screen->GetWidgetFromName(FName(*Control)));
					if (!Button || !Button->GetIsEnabled() || !Button->IsVisible())
					{
						return TEXT("Unavailable selection control");
					}
					Button->OnClicked.Broadcast();
					Report += TEXT("Clicked ") + Control + TEXT(" ");
				}
				for (const TCHAR* Label : {TEXT("Title_0"), TEXT("Title_1"), TEXT("Title_2"), TEXT("ConfirmText")})
				{
					if (UTextBlock* Block = Cast<UTextBlock>(Screen->GetWidgetFromName(Label)))
					{
						Report += Block->GetText().ToString() + TEXT(" ");
					}
				}
			}
		}
	}
	return Report;
}
