#include "TDLabToolset.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/Image.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Debug/TDMasterYiFigure.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "LevelEditorSubsystem.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintOperationUtils.h"

namespace
{
	UWidgetBlueprint* MakeYiGuide()
	{
		const FString Path = TEXT("/Game/MasterYi/UI/WBP_MasterYiGuide");
		if (FPackageName::DoesPackageExist(Path))
		{
			return LoadObject<UWidgetBlueprint>(nullptr, *(Path + TEXT(".WBP_MasterYiGuide")));
		}
		const TCHAR* Ids[] = { TEXT("Portrait"), TEXT("P"), TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R") };
		TArray<UTexture2D*> Icons;
		for (const TCHAR* Id : Ids)
		{
			UTexture2D* Icon = LoadObject<UTexture2D>(nullptr,
				*FString::Printf(TEXT("/Game/MasterYi/UI/T_MasterYi_%s.T_MasterYi_%s"), Id, Id));
			if (!Icon) return nullptr;
			Icons.Add(Icon);
		}
		UPackage* Package = CreatePackage(*Path);
		UWidgetBlueprint* BP = FWidgetBlueprintOperationUtils::CreateWidgetBlueprint(Package, TEXT("WBP_MasterYiGuide"), BPTYPE_Normal,
			UUserWidget::StaticClass(), UCanvasPanel::StaticClass(), NAME_None, false);
		if (!BP) return nullptr;
		UCanvasPanel* Canvas = CastChecked<UCanvasPanel>(BP->WidgetTree->RootWidget);
		const FLinearColor Dark(.006f,.016f,.024f,.91f), Gold(.95f,.72f,.32f), Jade(.42f,1.f,.65f);
		const FVector2D TL(0,0), TR(1,0), Bottom(.5,1);
		auto Place = [&](UWidget* Widget, FVector2D Anchor, double X, double Y, double W, double H)
		{
			BP->OnVariableAdded(Widget->GetFName());
			UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget);
			Slot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
			Slot->SetAlignment(FVector2D(0.,0.));
			Slot->SetPosition(FVector2D(X,Y));
			Slot->SetSize(FVector2D(W,H));
			Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
		};
		auto Plate = [&](FVector2D Anchor, double X, double Y, double W, double H, FLinearColor Color, UTexture2D* Texture = nullptr)
		{
			UImage* Image = BP->WidgetTree->ConstructWidget<UImage>();
			if (Texture) Image->SetBrushFromTexture(Texture);
			Image->SetColorAndOpacity(Color);
			Place(Image, Anchor, X,Y,W,H);
		};
		auto Caption = [&](FVector2D Anchor, double X, double Y, double W, const TCHAR* Words, int32 Size, FLinearColor Ink)
		{
			UTextBlock* Block = BP->WidgetTree->ConstructWidget<UTextBlock>();
			Block->SetText(FText::FromString(Words));
			FSlateFontInfo Font = Block->GetFont();
			Font.Size = Size;
			Block->SetFont(Font);
			Block->SetColorAndOpacity(FSlateColor(Ink));
			Block->SetJustification(ETextJustify::Center);
			Place(Block, Anchor, X,Y,W,Size*2+8);
		};
		Plate(TL,36,32,272,90,Dark);
		Plate(TL,36,32,3,90,Gold);
		Plate(TL,48,40,74,74,Gold);
		Plate(TL,50,42,70,70,FLinearColor::White,Icons[0]);
		Caption(TL,128,42,168,TEXT("无极剑圣"),22,Gold);
		Caption(TL,128,84,168,TEXT("M A S T E R   Y I"),13,Jade);
		Plate(TR,-399,32,363,86,Dark);
		Caption(TR,-399,43,363,TEXT("空格  普攻     /     T  循环播放"),16,FLinearColor::White);
		Caption(TR,-399,79,363,TEXT("V  切换视角     /     退格  待机"),15,Jade);
		const TCHAR* Moves[] = { TEXT("双重打击"), TEXT("阿尔法突袭"), TEXT("冥想"), TEXT("无极剑道"), TEXT("高原血统") };
		Plate(Bottom,-358,-119,716,100,Dark);
		Plate(Bottom,-358,-119,716,2,Gold);
		for (int32 i=0; i<5; ++i)
		{
			double X = (i-2)*140.;
			Plate(Bottom,X-26,-107,52,52,Gold);
			Plate(Bottom,X-24,-105,48,48,FLinearColor::White,Icons[i+1]);
			Plate(Bottom,X-42,-101,25,30,Dark);
			Caption(Bottom,X-42,-99,25,Ids[i+1],15,Jade);
			Caption(Bottom,X-67,-51,134,Moves[i],14,FLinearColor::White);
		}
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
		FKismetEditorUtilities::CompileBlueprint(BP);
		if (!BP->GeneratedClass || BP->Status == BS_Error) return nullptr;
		FAssetRegistryModule::AssetCreated(BP);
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		const FString File = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
		return UPackage::SavePackage(Package, BP, *File, Args) ? BP : nullptr;
	}
}

FString UTDLabToolset::CreateYiStage()
{
	const FString Path = TEXT("/Game/Maps/L_MasterYi");
	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (GEditor->PlayWorld || !World || World->GetOutermost()->IsDirty() || FString(FApp::GetProjectName()) != TEXT("SimpleTD"))
	{
		return TEXT("Requires clean SimpleTD level outside PIE");
	}
	if (FPackageName::DoesPackageExist(Path)) return TEXT("Existing stage preserved");
	UBlueprint* BP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/MasterYi/BP_MasterYi.BP_MasterYi"));
	UWidgetBlueprint* Guide = MakeYiGuide();
	if (!BP || !BP->GeneratedClass || !Guide || !Guide->GeneratedClass) return TEXT("Missing blueprints");
	UStaticMesh* Disc = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* Floor = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Defense/MI_Slate.MI_Slate"));
	UMaterialInterface* Rim = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Defense/MI_Brass.MI_Brass"));
	UMaterialInterface* Ground = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Defense/MI_Stone.MI_Stone"));
	if (!Disc || !Floor || !Rim || !Ground) return TEXT("Missing arena surfaces");
	ULevelEditorSubsystem* Levels = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>();
	if (!Levels || !Levels->NewLevel(Path, false)) return TEXT("Cannot create stage");
	World = GEditor->GetEditorWorldContext().World();
	AWorldSettings* Settings = World->GetWorldSettings();
	Settings->Modify();
	Settings->DefaultGameMode = AGameModeBase::StaticClass();
	Settings->MarkPackageDirty();
	World->SpawnActor<APlayerStart>(FVector(-1800, 0, 100), FRotator::ZeroRotator);
	ADirectionalLight* Light = World->SpawnActor<ADirectionalLight>();
	Light->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Light->SetActorRotation(FRotator(-52, 144, 0));
	Light->GetLightComponent()->SetIntensity(3.6f);
	auto Layer = [&](const TCHAR* Name, double Radius, double Top, UMaterialInterface* Material)
	{
		AStaticMeshActor* Plate = World->SpawnActor<AStaticMeshActor>(FVector(0,0,Top-10.),FRotator::ZeroRotator);
		Plate->SetActorLabel(Name);
		UStaticMeshComponent* Body = Plate->GetStaticMeshComponent();
		Body->SetStaticMesh(Disc);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Body->SetMaterial(0, Material);
		Plate->SetActorScale3D(FVector(Radius/50., Radius/50., .2));
	};
	Layer(TEXT("Backdrop"), 19000., -12., Floor);
	Layer(TEXT("Inlay"), 735., -7., Rim);
	Layer(TEXT("Practice court"), 731., -5., Ground);
	Layer(TEXT("Accent"), 314., -2., Rim);
	Layer(TEXT("Plinth seat"), 310., 0., Floor);
	ATDMasterYiFigure* Yi = World->SpawnActor<ATDMasterYiFigure>(BP->GeneratedClass,FVector(0,0,115.),FRotator::ZeroRotator);
	if (!Yi) return TEXT("Cannot spawn figure");
	Yi->Modify();
	Yi->PreviewOverlay = Guide->GeneratedClass;
	Yi->SetActorLabel(TEXT("Master Yi"));
	Yi->MarkPackageDirty();
	return Levels->SaveCurrentLevel() ? InspectMasterYi() : TEXT("Stage save failed");
}
