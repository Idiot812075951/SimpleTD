#include "TDLabToolset.h"

#include "Animation/AnimSequence.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Debug/TDSinevaFigure.h"
#include "Editor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "LevelEditorSubsystem.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

FString UTDLabToolset::CreateSinevaStage()
{
	const FString Path(TEXT("/Game/Maps/L_Sineva"));
	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (GEditor->PlayWorld || !World || World->GetOutermost()->IsDirty() ||
		FString(FApp::GetProjectName()) != TEXT("SimpleTD"))
	{
		return TEXT("Blocked: wrong project, dirty map or PIE");
	}
	if (FPackageName::DoesPackageExist(Path))
	{
		if (World->GetOutermost()->GetName() != Path)
		{
			return TEXT("Existing stage preserved");
		}
		for (TActorIterator<ATDSinevaFigure> It(World); It; ++It)
		{
			It->Figure->Modify();
			It->Figure->EmptyOverrideMaterials();
			It->Figure->MarkPackageDirty();
		}
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			It->GetLightComponent()->Modify();
			It->GetLightComponent()->SetSpecularScale(.58f);
			It->MarkPackageDirty();
		}
		return GEditor->GetEditorSubsystem<ULevelEditorSubsystem>()->SaveCurrentLevel() ?
			InspectSineva() : TEXT("Cannot refresh stage");
	}
	USkeletalMesh* Hero = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Sineva/SK_Sineva_Classic.SK_Sineva_Classic"));
	UAnimSequence* Reel = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Sineva/A_Sineva_Showcase.A_Sineva_Showcase"));
	UStaticMesh* Base = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Darius/SM_SharedPlinth.SM_SharedPlinth"));
	UStaticMesh* Disc = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* Slate = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Defense/MI_Slate.MI_Slate"));
	UMaterialInterface* Bronze = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Defense/MI_Brass.MI_Brass"));
	UMaterialInterface* Stone = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Defense/MI_Stone.MI_Stone"));
	if (!Hero || !Reel || Reel->GetSkeleton() != Hero->GetSkeleton() || !Base || !Disc || !Slate || !Bronze || !Stone)
	{
		return TEXT("Missing Sineva stage resources");
	}
	ULevelEditorSubsystem* Levels = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>();
	if (!Levels || !Levels->NewLevel(Path, false))
	{
		return TEXT("Failed to create stage");
	}
	World = GEditor->GetEditorWorldContext().World();
	AWorldSettings* Settings = World->GetWorldSettings();
	Settings->Modify();
	Settings->DefaultGameMode = ATDSinevaStageMode::StaticClass();
	Settings->MarkPackageDirty();
	World->SpawnActor<APlayerStart>(FVector(-6000., 0., 150.), FRotator::ZeroRotator);
	auto Light = [World](const TCHAR* Label, FRotator Angle, float Power, FLinearColor Color, bool bShadow)
	{
		ADirectionalLight* Source = World->SpawnActor<ADirectionalLight>();
		Source->SetActorLabel(Label);
		Source->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		Source->SetActorRotation(Angle);
		Source->GetLightComponent()->SetIntensity(Power);
		Source->GetLightComponent()->SetLightColor(Color);
		Source->GetLightComponent()->SetSpecularScale(.58f);
		Source->GetLightComponent()->SetCastShadows(bShadow);
	};
	Light(TEXT("01 | Soft key"), FRotator(-48., 143., 0.), 3.3f, FLinearColor(1.f, .93f, .85f), true);
	Light(TEXT("02 | Steel blue rim"), FRotator(-21., -19., 0.), 2.3f, FLinearColor(.46f, .72f, 1.f), false);
	Light(TEXT("03 | Window fill"), FRotator(-16., -126., 0.), .86f, FLinearColor(.78f, .89f, 1.f), false);
	auto Surface = [World, Disc](const TCHAR* Label, double Radius, double Height, UMaterialInterface* Material)
	{
		AStaticMeshActor* Ring = World->SpawnActor<AStaticMeshActor>(FVector(0., 0., Height - 10.), FRotator::ZeroRotator);
		Ring->SetActorLabel(Label);
		UStaticMeshComponent* Part = Ring->GetStaticMeshComponent();
		Part->SetStaticMesh(Disc);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetMaterial(0, Material);
		Ring->SetActorScale3D(FVector(Radius / 50., Radius / 50., .2));
	};
	Surface(TEXT("Backdrop"), 30000., -11., Slate);
	Surface(TEXT("Outer inlay"), 908., -8., Bronze);
	Surface(TEXT("Deck"), 902., -7., Stone);
	Surface(TEXT("Inner inlay"), 352., -4., Bronze);
	Surface(TEXT("Podium"), 348., -2., Slate);
	Surface(TEXT("Plinth collar"), 273., -.5, Bronze);
	Surface(TEXT("Mount"), 270., 0., Slate);
	const float Seat = -Base->GetBoundingBox().Min.Z;
	ATDSinevaFigure* Actor = World->SpawnActor<ATDSinevaFigure>(FVector(0., 0., Seat), FRotator::ZeroRotator);
	if (!Actor)
	{
		return TEXT("Failed to spawn Sineva");
	}
	Actor->Modify();
	Actor->SetActorLabel(TEXT("03 | Sineva"));
	Actor->Plinth->SetStaticMesh(Base);
	Actor->Figure->SetSkeletalMesh(Hero);
	Actor->Figure->OverrideAnimationData(Reel, true, true, 398.f / 24.f, 1.f);
	const FVector Right = Actor->Figure->GetSocketLocation(TEXT("cap_l")) - Actor->Figure->GetSocketLocation(TEXT("cap_r"));
	Actor->Figure->SetRelativeRotation(FRotator(0., -FVector::CrossProduct(Right, FVector::UpVector).Rotation().Yaw, 0.));
	Actor->MarkPackageDirty();
	return Levels->SaveCurrentLevel() ? InspectSineva() : TEXT("Failed to save Sineva stage");
}

