#include "Debug/TDMasterYiFigure.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraTypes.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"

ATDMasterYiFigure::ATDMasterYiFigure()
{
	Base = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plinth"));
	SetRootComponent(Base);
	Hero = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("MasterYi"));
	Hero->SetupAttachment(Base);
	Aura = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SkillFX"));
	Aura->SetupAttachment(Hero);
	Aura->SetCastShadow(false);
	for (UPrimitiveComponent* Part : TArray<UPrimitiveComponent*>{ Base.Get(), Hero.Get(), Aura.Get() })
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetGenerateOverlapEvents(false);
		Part->SetBoundsScale(2.5f);
	}
}

void ATDMasterYiFigure::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyFigure();
}

void ATDMasterYiFigure::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	if (!HasActorBegunPlay() && Hero && !Hero->GetSkeletalMeshAsset())
	{
		ApplyFigure();
	}
}

void ATDMasterYiFigure::ApplyFigure()
{
	if (!Figure || !Plinth || !Effects || !AnimClass)
	{
		const ATDMasterYiFigure* Template = GetClass()->GetDefaultObject<ATDMasterYiFigure>();
		Figure = Template->Figure;
		Plinth = Template->Plinth;
		Effects = Template->Effects;
		AnimClass = Template->AnimClass;
		Actions = Template->Actions;
	}
	Base->SetStaticMesh(Plinth);
	Hero->SetSkeletalMesh(Figure);
	Hero->SetAnimInstanceClass(AnimClass);
	Aura->SetSkeletalMesh(Effects);
	Aura->SetLeaderPoseComponent(Hero, true);
	// The FX reference pose contains all of the wisp geometry at the origin.
	Aura->SetHiddenInGame(true);
	Aura->SetVisibility(false);
	if (Figure)
	{
		const FVector Right = Hero->GetSocketTransform(TEXT("thigh_r"), RTS_Component).GetLocation()
			- Hero->GetSocketTransform(TEXT("thigh_l"), RTS_Component).GetLocation();
		Hero->SetRelativeRotation(FRotator(0., -FVector::CrossProduct(Right, FVector::UpVector).Rotation().Yaw, 0.));
	}
}

void ATDMasterYiFigure::BeginPlay()
{
	Super::BeginPlay();
	if (!Hero->GetSkeletalMeshAsset() || !Hero->GetAnimInstance())
	{
		ApplyFigure();
	}
	Aura->SetLeaderPoseComponent(Hero, true);
	Aura->SetVisibility(true);
	Aura->SetHiddenInGame(false);
	if (PreviewOverlay && GetNetMode() != NM_DedicatedServer)
	{
		PreviewTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ATDMasterYiFigure::StartPreview);
	}
}

void ATDMasterYiFigure::StartPreview()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->IsLocalController())
	{
		return;
	}
	if (APawn* PreviewPawn = PC->GetPawn())
	{
		PreviewPawn->SetActorHiddenInGame(true);
		PC->SetIgnoreMoveInput(true);
	}
	PC->SetViewTarget(this);
	EnableInput(PC);
	for (const FKey& Key : { EKeys::SpaceBar, EKeys::P, EKeys::Q, EKeys::W, EKeys::E, EKeys::R, EKeys::V, EKeys::T, EKeys::BackSpace })
	{
		InputComponent->BindKey(Key, IE_Pressed, this, &ATDMasterYiFigure::Input);
	}
	Overlay = CreateWidget<UUserWidget>(PC, PreviewOverlay);
	if (Overlay)
	{
		Overlay->AddToViewport();
	}
}

void ATDMasterYiFigure::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(PreviewTimer);
	if (PreviewOverlay && GetWorld()->GetFirstPlayerController())
	{
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		if (PC->GetViewTarget() == this && PC->GetPawn())
		{
			PC->GetPawn()->SetActorHiddenInGame(false);
			PC->SetIgnoreMoveInput(false);
			PC->SetViewTarget(PC->GetPawn());
		}
	}
	if (Overlay)
	{
		Overlay->RemoveFromParent();
	}
	Super::EndPlay(Reason);
}

void ATDMasterYiFigure::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	const FVector Center = GetActorLocation() + FVector(0, 0, bOverhead ? 98. : 95.);
	const FRotator Angle(bOverhead ? 53. : 31., -18., 0.);
	OutResult.Location = Center + Angle.Vector() * (bOverhead ? 1330. : 1230.);
	OutResult.Rotation = (Center - OutResult.Location).Rotation();
	OutResult.FOV = 65.f;
	OutResult.bConstrainAspectRatio = false;
	OutResult.PostProcessBlendWeight = 1.f;
	FPostProcessSettings& Post = OutResult.PostProcessSettings;
	Post.bOverride_AutoExposureMethod = true;
	Post.AutoExposureMethod = AEM_Manual;
	Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post.AutoExposureApplyPhysicalCameraExposure = false;
	Post.bOverride_AutoExposureBias = true;
	Post.AutoExposureBias = -.22f;
	Post.bOverride_MotionBlurAmount = true;
	Post.MotionBlurAmount = 0.f;
	Post.bOverride_DynamicGlobalIlluminationMethod = true;
	Post.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
}

bool ATDMasterYiFigure::PlayMotion(FName Motion, float Rate)
{
	UAnimInstance* Anim = Hero->GetAnimInstance();
	if (!Anim || !FMath::IsFinite(Rate) || Rate <= 0.f)
	{
		return false;
	}
	if (Motion == TEXT("Idle"))
	{
		Anim->StopSlotAnimation(0.f, TEXT("DefaultSlot"));
		return true;
	}
	UAnimSequence* Clip = Actions.FindRef(Motion);
	if (!Clip)
	{
		return false;
	}
	Anim->StopSlotAnimation(0.f, TEXT("DefaultSlot"));
	return Anim->PlaySlotAnimationAsDynamicMontage(Clip, TEXT("DefaultSlot"), .035f, .065f, Rate) != nullptr;
}

void ATDMasterYiFigure::Input(FKey Key)
{
	Preview(Key == EKeys::SpaceBar ? FName(TEXT("Attack")) : Key.GetFName());
}

bool ATDMasterYiFigure::Preview(FName Command)
{
	if (Command == TEXT("V"))
	{
		bOverhead = !bOverhead;
		return true;
	}
	GetWorldTimerManager().ClearTimer(PreviewTimer);
	if (Command == TEXT("T") && Playlist == INDEX_NONE)
	{
		Playlist = 0;
		NextMotion();
		return Playlist != INDEX_NONE;
	}
	Playlist = INDEX_NONE;
	return PlayMotion(Command == TEXT("BackSpace") || Command == TEXT("T") ? FName(TEXT("Idle")) : Command);
}

void ATDMasterYiFigure::NextMotion()
{
	static const FName Order[] = { TEXT("Attack"), TEXT("P"), TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R") };
	const FName Action = Order[Playlist];
	if (!PlayMotion(Action))
	{
		Playlist = INDEX_NONE;
		return;
	}
	Playlist = (Playlist + 1) % UE_ARRAY_COUNT(Order);
	GetWorldTimerManager().SetTimer(PreviewTimer, this, &ATDMasterYiFigure::NextMotion, Actions[Action]->GetPlayLength() + .3f);
}

FString ATDMasterYiFigure::Describe() const
{
	UAnimInstance* Anim = Hero->GetAnimInstance();
	if (!Hero->GetSkeletalMeshAsset() || !Anim)
	{
		return FString::Printf(TEXT("Unbound mesh=%s Figure=%s ABP=%s Clips=%d"), *GetNameSafe(Hero->GetSkeletalMeshAsset()),
			*GetNameSafe(Figure), *GetNameSafe(AnimClass.Get()), Actions.Num());
	}
	UAnimMontage* Active = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
	return FString::Printf(TEXT("ABP=%s Clip=%s Time=%.3f Overhead=%d Auto=%d FX=%d Body=%.4f Tip=%s"),
		*GetNameSafe(Anim ? Anim->GetClass() : nullptr), *GetNameSafe(Active ? Active->GetFirstAnimReference() : nullptr),
		Active ? Anim->Montage_GetPosition(Active) : 0.f, bOverhead, Playlist != INDEX_NONE,
		Aura->LeaderPoseComponent.Get() == Hero.Get(), Hero->GetSocketTransform(TEXT("body")).GetScale3D().X,
		*Hero->GetSocketLocation(TEXT("fx_tip")).ToCompactString());
}
