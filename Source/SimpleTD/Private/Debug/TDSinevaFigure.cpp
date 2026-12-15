#include "Debug/TDSinevaFigure.h"

#include "Camera/CameraTypes.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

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
	for (const FKey& Key : { EKeys::SpaceBar, EKeys::P, EKeys::G, EKeys::V, EKeys::X, EKeys::B, EKeys::C, EKeys::T, EKeys::H, EKeys::F,
		EKeys::Q, EKeys::W, EKeys::E, EKeys::R, EKeys::U })
	{
		PlayerInputComponent->BindKey(Key, IE_Pressed, this, &ATDSinevaCamera::Input);
	}
}

void ATDSinevaCamera::Input(FKey Key)
{
	if (ATDSinevaFigure* Actor = Stage.Get())
	{
		Actor->Input(Key);
	}
}

void ATDSinevaFigure::ShowFrame(int32 Frame, bool bFreeze)
{
	Figure->SetPosition((Frame - 1) / 24.f, false);
	Figure->SetPlayRate(bFreeze ? 0.f : 1.f);
}

void ATDSinevaFigure::Input(FKey Key)
{
	if (Key == EKeys::C)
	{
		View = (View + 1) % 3;
		return;
	}
	if (Key == EKeys::F)
	{
		Figure->SetPlayRate(Figure->GetPlayRate() == 0.f ? 1.f : 0.f);
		return;
	}
	// One-based chapter starts in the 24 fps source reel.
	static const TMap<FKey, int32> Chapters = {
		{ EKeys::T, 1 }, { EKeys::SpaceBar, 104 }, { EKeys::P, 29 }, { EKeys::V, 45 },
		{ EKeys::G, 132 }, { EKeys::X, 222 }, { EKeys::B, 399 }, { EKeys::H, 390 },
		{ EKeys::Q, 576 }, { EKeys::W, 487 }, { EKeys::E, 413 }, { EKeys::R, 222 }, { EKeys::U, 250 }
	};
	if (const int32* Frame = Chapters.Find(Key))
	{
		if (Key == EKeys::H || Key == EKeys::T)
		{
			View = 0;
		}
		ShowFrame(*Frame, Key == EKeys::H);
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
