#include "Debug/TDSinevaFigure.h"

#include "Camera/CameraTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

ATDSinevaFigure::ATDSinevaFigure()
{
	Plinth = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plinth"));
	SetRootComponent(Plinth);
	Figure = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Sineva"));
	Figure->SetupAttachment(Plinth);
	for (UPrimitiveComponent* Part : TArray<UPrimitiveComponent*>{ Plinth.Get(), Figure.Get() })
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
	}
	Figure->SetBoundsScale(3.f);
	Figure->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
}

void ATDSinevaFigure::BeginPlay()
{
	Super::BeginPlay();
	ShowFrame(1, false);
}

ATDSinevaStageMode::ATDSinevaStageMode()
{
	DefaultPawnClass = ATDSinevaCamera::StaticClass();
}

ATDSinevaCamera::ATDSinevaCamera()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("StageOrigin")));
	SetActorEnableCollision(false);
	bAlwaysRelevant = true;
}

void ATDSinevaCamera::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<ATDSinevaFigure> It(GetWorld()); It; ++It)
	{
		Stage = *It;
		break;
	}
}

void ATDSinevaCamera::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	if (ATDSinevaFigure* Actor = Stage.Get())
	{
		Actor->CalcCamera(DeltaTime, OutResult);
	}
	else
	{
		Super::CalcCamera(DeltaTime, OutResult);
	}
}

void ATDSinevaCamera::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	InputBindings.Bind(Cast<APlayerController>(GetController()), PlayerInputComponent, InputContext, this, &ThisClass::HandleAction);
}

void ATDSinevaCamera::UnPossessed()
{
	InputBindings.Reset();
	Super::UnPossessed();
}

void ATDSinevaCamera::EndPlay(const EEndPlayReason::Type Reason)
{
	InputBindings.Reset();
	Super::EndPlay(Reason);
}

void ATDSinevaCamera::HandleAction(FName Command)
{
	if (ATDSinevaFigure* Actor = Stage.Get())
	{
		Actor->HandleAction(Command);
	}
}

void ATDSinevaFigure::ShowFrame(int32 Frame, bool bFreeze)
{
	Figure->SetPosition((Frame - 1) / 24.f, false);
	Figure->SetPlayRate(bFreeze ? 0.f : 1.f);
}

void ATDSinevaFigure::HandleAction(FName Command)
{
	if (Command == TEXT("NextView"))
	{
		View = (View + 1) % 3;
		return;
	}
	if (Command == TEXT("Pause"))
	{
		Figure->SetPlayRate(Figure->GetPlayRate() == 0.f ? 1.f : 0.f);
		return;
	}
	// One-based chapter starts in the 24 fps source reel.
	static const TMap<FName, int32> Chapters = {
		{ TEXT("Preview"), 1 }, { TEXT("Attack"), 104 }, { TEXT("P"), 29 }, { TEXT("Grapple"), 45 },
		{ TEXT("Grenade"), 132 }, { TEXT("Counter"), 399 }, { TEXT("Hold"), 390 },
		{ TEXT("Q"), 576 }, { TEXT("W"), 487 }, { TEXT("E"), 413 }, { TEXT("R"), 222 }, { TEXT("ShieldAttack"), 250 }
	};
	if (const int32* Frame = Chapters.Find(Command))
	{
		if (Command == TEXT("Hold") || Command == TEXT("Preview"))
		{
			View = 0;
		}
		ShowFrame(*Frame, Command == TEXT("Hold"));
	}
}

void ATDSinevaFigure::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	const FVector Focus = Figure->GetSocketLocation(TEXT("stage_target"));
	const FVector Offset = Figure->GetSocketLocation(TEXT("stage_eye")) - Focus;
	const bool bDirector = View == 0 && Offset.SizeSquared() > 100.;
	const FVector Center = bDirector ? Focus : GetActorLocation() + FVector(0., 0., 165.);
	// The two stage markers carry one tenth of the orthographic width, in the viewing direction.
	FRotator Angle = bDirector ? Offset.Rotation() : FRotator(View == 2 ? 54. : 17., -154., 0.);
	// Keep the far edge of the studio floor outside the frame during the low shield close-up.
	Angle.Pitch = FMath::Max(14.5, Angle.Pitch);
	const FVector Eye = Angle.Vector() * (bDirector ? Offset.Size() * 22.4 : 2840.);
	OutResult.Location = Center + Eye;
	OutResult.Rotation = (-Eye).Rotation();
	OutResult.FOV = 28.f;
	OutResult.bConstrainAspectRatio = false;
	OutResult.PostProcessBlendWeight = 1.f;
	FPostProcessSettings& Post = OutResult.PostProcessSettings;
	Post.bOverride_AutoExposureMethod = true;
	Post.AutoExposureMethod = AEM_Manual;
	Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post.AutoExposureApplyPhysicalCameraExposure = false;
	Post.bOverride_AutoExposureBias = true;
	Post.AutoExposureBias = -.18f;
	Post.bOverride_MotionBlurAmount = true;
	Post.MotionBlurAmount = 0.f;
	Post.bOverride_DynamicGlobalIlluminationMethod = true;
	Post.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
}
