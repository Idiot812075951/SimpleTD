#include "Defense/TDDefenseTower.h"

#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Camera/CameraTypes.h"
#include "Combat/TDCombatComponent.h"
#include "TimerManager.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Abilities/GameplayAbility.h"
#include "Combat/TDAttributeSet.h"
#include "Combat/TDAbility.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

ATDDefenseTower::ATDDefenseTower()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
	Hero = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Hero"));
	Hero->SetupAttachment(GetRootComponent());
	Hero->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hero->SetGenerateOverlapEvents(false);
	Hero->SetBoundsScale(2.5f);
	// A tower must process montage events even off-screen and on a dedicated server.
	Hero->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Hero->bEnableUpdateRateOptimizations = false;
	Combat = CreateDefaultSubobject<UTDCombatComponent>(TEXT("Combat"));
	CreateDefaultSubobject<UTDAttributeSet>(TEXT("Attributes"));
	bReplicates = true;
	SetReplicateMovement(true);
	bAlwaysRelevant = true;
}

void ATDDefenseTower::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	Hero->SetRelativeRotation(FRotator(0., VisualYaw, 0.));
	Hero->SetRelativeScale3D(FVector(VisualScale));
	Hero->SetRelativeLocation(FVector(0., 0., VisualHeight));
	Hero->SetSkeletalMesh(HeroMesh.LoadSynchronous());
	Hero->SetAnimInstanceClass(HeroAnimClass.LoadSynchronous());
	Combat->InitAbilityActorInfo(this, this);
}

void ATDDefenseTower::BeginPlay()
{
	Super::BeginPlay();
	Combat->OnEffectsChanged.AddUObject(this, &ATDDefenseTower::NotifyChanged);
	Combat->OnAutomationChanged.AddUObject(this, &ATDDefenseTower::NotifyChanged);
	if (!HasAuthority())
	{
		return;
	}
	Combat->OnManualResult.AddUObject(this, &ThisClass::ClientManualResult);
	Levels.Init(0, static_cast<int32>(ETDStat::Count));
	if (!ensureMsgf(Combat->InitializeCombat(StartingStats), TEXT("Invalid starting stats on %s"), *GetName()))
	{
		return;
	}
	GrantLoadout(*Combat, true);
}

void ATDDefenseTower::GrantLoadout(UTDCombatComponent& Unit, bool bAuto) const
{
	for (const FTDGrantedSkill& Grant : HeroAbilities)
	{
		ensure(Unit.Grant(Grant.Ability, bAuto && Grant.bAutomatic, Grant.Level));
	}
}

bool ATDDefenseTower::HasSkill(TSubclassOf<UGameplayAbility> Parent) const
{
	return HeroAbilities.ContainsByPredicate([Parent](const FTDGrantedSkill& Grant)
	{
		return Grant.Ability && Grant.Ability->IsChildOf(Parent);
	});
}

float ATDDefenseTower::SkillRange(FName Slot) const
{
	for (const FTDGrantedSkill& Grant : HeroAbilities)
	{
		const auto* Ability = Cast<UTDAbility>(Grant.Ability.GetDefaultObject());
		if (Ability && Ability->Slot == Slot)
		{
			return Ability->GetRange();
		}
	}
	return 0.f;
}

UAbilitySystemComponent* ATDDefenseTower::GetAbilitySystemComponent() const
{
	return Combat;
}

void ATDDefenseTower::GameplayCueDefaultHandler(EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters)
{
	if (EventType == EGameplayCueEvent::Executed)
	{
		Combat->OnCue.Broadcast(Parameters);
	}
}

void ATDDefenseTower::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	Combat->InitAbilityActorInfo(this, this);
}

void ATDDefenseTower::OnRep_Controller()
{
	Super::OnRep_Controller();
	Combat->InitAbilityActorInfo(this, this);
}

float ATDDefenseTower::Value(int32 Index) const
{
	return Rule(Index) ? Combat->GetStat(static_cast<ETDStat>(Index)) : 0.f;
}

bool ATDDefenseTower::IsAutomatic() const
{
	return Combat->IsAutomatic(TEXT("Attack"));
}

void ATDDefenseTower::EndPlay(const EEndPlayReason::Type Reason)
{
	Combat->OnEffectsChanged.RemoveAll(this);
	Combat->OnAutomationChanged.RemoveAll(this);
	Combat->OnManualResult.RemoveAll(this);
	GetWorldTimerManager().ClearTimer(FeedbackTimer);
	Super::EndPlay(Reason);
}

void ATDDefenseTower::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// Towers do not predict pawn movement. The owning client also needs the server's aim.
	RESET_REPLIFETIME_CONDITION_FAST(AActor, ReplicatedMovement, COND_None);
	DOREPLIFETIME(ATDDefenseTower, Gold);
	DOREPLIFETIME(ATDDefenseTower, Kills);
	DOREPLIFETIME(ATDDefenseTower, Levels);
}

void ATDDefenseTower::OnRep_ReplicatedMovement()
{
	Super::OnRep_ReplicatedMovement();
	if (GetLocalRole() == ROLE_AutonomousProxy)
	{
		SetActorRotation(GetReplicatedMovement().Rotation);
	}
}

void ATDDefenseTower::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	const FVector Focus = GetActorLocation() + FVector(0, 217, 66);
	OutResult.Location = Focus + FVector(-1140, 0, 1400);
	OutResult.Rotation = (Focus - OutResult.Location).Rotation();
	OutResult.FOV = 56.f;
	OutResult.bConstrainAspectRatio = false;
	OutResult.PostProcessBlendWeight = 1.f;
	FPostProcessSettings& Post = OutResult.PostProcessSettings;
	Post.bOverride_AutoExposureMethod = true;
	Post.AutoExposureMethod = AEM_Manual;
	Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post.AutoExposureApplyPhysicalCameraExposure = false;
	Post.bOverride_AutoExposureBias = true;
	Post.AutoExposureBias = -.68f;
	Post.bOverride_MotionBlurAmount = true;
	Post.MotionBlurAmount = 0.f;
	Post.bOverride_DynamicGlobalIlluminationMethod = true;
	Post.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
	Post.bOverride_ReflectionMethod = true;
	Post.ReflectionMethod = EReflectionMethod::None;
}

void ATDDefenseTower::ClientManualResult_Implementation(FName Slot, ETDInputResult Result)
{
	FeedbackSlot = Slot;
	Feedback = Result;
	GetWorldTimerManager().SetTimer(FeedbackTimer, this, &ThisClass::ClearFeedback,
		Result == ETDInputResult::Queued ? 1.6f : 1.f, false);
	NotifyChanged();
}

void ATDDefenseTower::ClearFeedback()
{
	FeedbackSlot = NAME_None;
	NotifyChanged();
}

void ATDDefenseTower::Command_Implementation(FName Action)
{
	if (!Combat->IsAlive())
	{
		if (Action == TEXT("Restart") && GetNetMode() == NM_Standalone)
		{
			UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
		}
		return;
	}
	if (Action == TEXT("ToggleAttack"))
	{
		ToggleAutomatic(TEXT("Attack"));
	}
	else
	{
		Combat->RequestManual(Action);
	}
}

void ATDDefenseTower::ToggleAutomatic_Implementation(FName Slot)
{
	if (Combat->IsAlive())
	{
		Combat->SetAutomatic(Slot, !Combat->IsAutomatic(Slot));
	}
}

bool ATDDefenseTower::IsPercent(ETDStat Stat)
{
	switch (Stat)
	{
	case ETDStat::Tenacity:
	case ETDStat::ArmorPenPercent:
	case ETDStat::MagicPenPercent:
	case ETDStat::CritChance:
	case ETDStat::CritDamage:
	case ETDStat::AttackSpeed:
	case ETDStat::LifeSteal:
	case ETDStat::Omnivamp:
	case ETDStat::HealShieldPower:
		return true;
	default:
		return false;
	}
}

const FTDUpgradeRule* ATDDefenseTower::Rule(int32 Index) const
{
	if (Index < 0 || Index >= static_cast<int32>(ETDStat::Count) || Index == static_cast<int32>(ETDStat::MoveSpeed))
	{
		return nullptr;
	}
	return Upgrades.FindByPredicate([Index](const FTDUpgradeRule& Entry)
	{
		return static_cast<int32>(Entry.Stat) == Index;
	});
}

int32 ATDDefenseTower::Level(int32 Index) const
{
	return Levels.IsValidIndex(Index) ? Levels[Index] : 0;
}

bool ATDDefenseTower::CanBuy(int32 Index) const
{
	const FTDUpgradeRule* Entry = Rule(Index);
	return Combat->IsAlive() && Entry && Levels.IsValidIndex(Index) && Levels[Index] < Entry->Limit &&
		Entry->Cost >= 0 && Gold >= Entry->Cost && FMath::IsFinite(Entry->Amount) && Entry->Amount > 0.f;
}

void ATDDefenseTower::Buy_Implementation(int32 Index)
{
	if (!CanBuy(Index))
	{
		return;
	}
	const FTDUpgradeRule& Entry = *Rule(Index);
	const float Amount = IsPercent(Entry.Stat) ? Entry.Amount * .01f : Entry.Amount;
	Gold -= Entry.Cost;
	++Levels[Index];
	if (!Combat->IncreaseBaseStat(Entry.Stat, Amount))
	{
		--Levels[Index];
		Gold += Entry.Cost;
		return;
	}
	NotifyChanged();
}

void ATDDefenseTower::CreditKill()
{
	if (HasAuthority() && Combat->IsAlive())
	{
		++Kills;
		Gold += FMath::Max(0, GoldPerKill);
		NotifyChanged();
	}
}

void ATDDefenseTower::NotifyChanged()
{
	OnRunChanged.Broadcast();
}
