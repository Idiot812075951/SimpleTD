#include "Hero/TDSinevaAbilities.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Hero/TDHeroSkills.h"
#include "Combat/TDCombatComponent.h"
#include "Combat/TDEffects.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace TDSineva
{
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Grenade, "Ability.Sineva.BladeGrenade");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Grapple, "Ability.Sineva.Grapple");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Bash, "Ability.Sineva.ShieldBash");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Suit, "Ability.Sineva.RiotSuit");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Shrapnel, "Effect.Sineva.Shrapnel");
	UE_DEFINE_GAMEPLAY_TAG(Armored, "Effect.Sineva.RiotSuit");
	UE_DEFINE_GAMEPLAY_TAG(RearBlock, "GameplayCue.Sineva.RearBlock");
	UE_DEFINE_GAMEPLAY_TAG(Block, "GameplayCue.Sineva.Block");
	UE_DEFINE_GAMEPLAY_TAG(BashCue, "GameplayCue.Sineva.Bash");
	UE_DEFINE_GAMEPLAY_TAG(CounterCue, "GameplayCue.Sineva.Counter");
	UE_DEFINE_GAMEPLAY_TAG(GrappleBashCue, "GameplayCue.Sineva.GrappleBash");
	UE_DEFINE_GAMEPLAY_TAG(GrenadeBurst, "GameplayCue.Sineva.GrenadeBurst");
	UE_DEFINE_GAMEPLAY_TAG(GrappleCable, "GameplayCue.Sineva.GrappleCable");
	UE_DEFINE_GAMEPLAY_TAG(KnockdownCue, "GameplayCue.Sineva.Knockdown");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(CounterLock, "Cooldown.Sineva.Counter");

	bool Roll(float Probability)
	{
		return Probability >= 1.f || (Probability > 0.f && FMath::FRand() < Probability);
	}

	UTDGA_ShieldBash* GetBash(UTDCombatComponent& Source)
	{
		auto* Spec = Source.FindGranted(UTDGA_ShieldBash::StaticClass());
		return Spec ? Cast<UTDGA_ShieldBash>(Spec->GetPrimaryInstance()) : nullptr;
	}
}

UTDGA_ShieldGuard::UTDGA_ShieldGuard()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
}

void UTDGA_ShieldGuard::OnGiveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(Info, Spec);
	if (Info->IsNetAuthority())
	{
		auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
		Source->BlockAttack.BindUObject(this, &ThisClass::TryBlock);
	}
}

void UTDGA_ShieldGuard::OnRemoveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec)
{
	if (Info->IsNetAuthority())
	{
		auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
		if (Source->BlockAttack.IsBoundToObject(this))
		{
			Source->BlockAttack.Unbind();
		}
	}
	Super::OnRemoveAbility(Info, Spec);
}

bool UTDGA_ShieldGuard::TryBlock(const FTDHit& Hit)
{
	auto& Source = *CastChecked<UTDCombatComponent>(GetAbilitySystemComponentFromActorInfo());
	auto& Attacker = *Hit.Source.Get();
	if (!Source.HasStatus(TDSineva::Armored))
	{
		if (!Source.InCone(Attacker, RearAngle, true) || !TDSineva::Roll(BlockChance))
		{
			return false;
		}
		Source.ExecuteGameplayCue(TDSineva::RearBlock, FGameplayCueParameters());
		return true;
	}
	const auto* Spec = Source.FindGranted(UTDGA_RiotSuit::StaticClass());
	const auto* Suit = Spec ? Cast<UTDGA_RiotSuit>(Spec->Ability) : nullptr;
	if (!Suit || !Source.InCone(Attacker, Suit->FrontAngle) ||
		!TDSineva::Roll(UTDAbility::AtLevel(Suit->BlockChance, Spec->Level)))
	{
		return false;
	}
	Source.ExecuteGameplayCue(TDSineva::Block, FGameplayCueParameters());
	auto* Bash = TDSineva::GetBash(Source);
	if (Bash && !Source.HasStatus(TDSineva::CounterLock) && Bash->HasBashTarget(Source) && TDSineva::Roll(Suit->CounterChance))
	{
		Bash->Request(UTDGA_ShieldBash::EOrigin::Counter);
	}
	return true;
}

UTDGA_BladeGrenade::UTDGA_BladeGrenade()
{
	Slot = TEXT("Q");
	Id = TDSineva::Grenade;
	ImpactCue = TDCombat::ImpactCue;
}

void UTDGA_BladeGrenade::ExecuteCast(UTDCombatComponent& Source, const FGameplayEventData* Event)
{
	Destination = Locked->GetOwner()->GetActorLocation();
	Destination.Z = Source.GetOwner()->GetActorLocation().Z;
	FGameplayCueParameters Cue;
	Cue.Location = Destination;
	Cue.RawMagnitude = FlightTime;
	Source.ExecuteGameplayCue(TDKit::CueQ, Cue);
	if (FlightTime <= 0.f)
	{
		Detonate();
		return;
	}
	auto* Wait = UAbilityTask_WaitDelay::WaitDelay(this, FlightTime);
	Wait->OnFinish.AddDynamic(this, &ThisClass::Detonate);
	Wait->ReadyForActivation();
}

void UTDGA_BladeGrenade::Detonate()
{
	auto& Source = *CastChecked<UTDCombatComponent>(GetAbilitySystemComponentFromActorInfo());
	if (!Source.IsAlive())
	{
		Finish();
		return;
	}
	FGameplayCueParameters Cue;
	Cue.Location = Destination;
	Cue.RawMagnitude = ExplosionRadius;
	Source.ExecuteGameplayCue(TDSineva::GrenadeBurst, Cue);
	const float AD = Source.GetStat(ETDStat::AttackDamage);
	const float Power = Ranked(Damage) + Ranked(AttackRatio) * AD;
	for (const auto& Weak : Source.GetTargets())
	{
		auto* Target = Weak.Get();
		if (Target && Target->IsTargetable() &&
			FVector::DistSquared2D(Target->GetOwner()->GetActorLocation(), Destination) <= FMath::Square(ExplosionRadius) &&
			Hit(Source, *Target, Power, ETDDamageType::Physical).Landed() && Target->IsAlive() && BleedEffect)
		{
			Target->ApplyPeriodic(Source.MakeHit(AD * Ranked(BleedRatio), ETDDamageType::Physical, Id),
				BleedEffect, TDSineva::Shrapnel);
		}
	}
	Finish();
}

UTDGA_Grapple::UTDGA_Grapple()
{
	Slot = TEXT("W");
	Id = TDSineva::Grapple;
	bArea = true;
}

void UTDGA_Grapple::ExecuteCast(UTDCombatComponent& Source, const FGameplayEventData* Event)
{
	FGameplayCueParameters Cue;
	Cue.RawMagnitude = TravelTime;
	Source.ExecuteGameplayCue(TDKit::CueW, Cue);
	Contact();
	if (TravelTime > 0.f)
	{
		auto* Wait = UAbilityTask_WaitDelay::WaitDelay(this, TravelTime);
		Wait->OnFinish.AddDynamic(this, &ThisClass::OnArrival);
		Wait->ReadyForActivation();
	}
	else
	{
		OnArrival();
	}
}

void UTDGA_Grapple::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	if (TravelTime <= 0.f)
	{
		return;
	}
	const FVector Center = Source.GetOwner()->GetActorLocation();
	for (UTDCombatComponent* Unit : Targets)
	{
		if (Unit->Stagger(Source, TravelTime, true))
		{
			const FVector Location = Unit->GetOwner()->GetActorLocation();
			const FVector Delta = Location - Center;
			const FVector End = Center + Delta.GetSafeNormal2D() * FMath::Min<double>(GatherDistance, Delta.Size2D());
			Unit->LaunchTo(FVector(End.X, End.Y, Location.Z), TravelTime);
			// Each victim has its own cue channel, including groups larger than the per-ASC cue limit.
			FGameplayCueParameters Cable;
			Cable.Instigator = Source.GetOwner();
			Cable.Location = Location;
			Cable.RawMagnitude = TravelTime;
			Unit->ExecuteGameplayCue(TDSineva::GrappleCable, Cable);
		}
	}
}

void UTDGA_Grapple::OnArrival()
{
	auto* Source = CastChecked<UTDCombatComponent>(GetAbilitySystemComponentFromActorInfo());
	if (auto* Bash = TDSineva::GetBash(*Source))
	{
		Bash->Request(UTDGA_ShieldBash::EOrigin::Grapple);
	}
	Finish();
}

UTDGA_ShieldBash::UTDGA_ShieldBash()
{
	Slot = TEXT("E");
	Id = TDSineva::Bash;
	bArea = true;
}

UTDCombatComponent* UTDGA_ShieldBash::SelectAutomaticTarget(const UTDCombatComponent& Source) const
{
	for (const auto& Weak : Source.GetTargets())
	{
		if (InRange(Source, Weak.Get()) && (Weak->HasStatus(TDCombat::Windup) || Weak->IsBusy()))
		{
			return Weak.Get();
		}
	}
	return Super::SelectAutomaticTarget(Source);
}

bool UTDGA_ShieldBash::HasBashTarget(const UTDCombatComponent& Source) const
{
	for (const auto& Weak : Source.GetTargets())
	{
		if (InRange(Source, Weak.Get()) && Source.InCone(*Weak.Get(), ConeDegrees))
		{
			return true;
		}
	}
	return false;
}

void UTDGA_ShieldBash::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event)
{
	auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
	Locked = FindTarget(*Source, false);
	Request(EOrigin::Standalone);
}

void UTDGA_ShieldBash::Request(EOrigin Origin)
{
	// Coalesce all requests before spending either cooldown. Triggered hits are independent of E's input lock.
	if (Origin > Pending)
	{
		Pending = Origin;
	}
	if (!ResolveTimer.IsValid())
	{
		ResolveTimer = GetWorld()->GetTimerManager().SetTimerForNextTick(this, &ThisClass::ResolveBash);
	}
}

void UTDGA_ShieldBash::OnRemoveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec)
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(ResolveTimer);
	}
	Super::OnRemoveAbility(Info, Spec);
}

void UTDGA_ShieldBash::ResolveBash()
{
	ResolveTimer.Invalidate();
	const EOrigin Origin = Pending;
	Pending = EOrigin::None;
	auto& Source = *CastChecked<UTDCombatComponent>(GetAbilitySystemComponentFromActorInfo());
	if (!Source.IsAlive() || Source.HasStatus(TDCombat::BlockAbilities))
	{
		Finish();
		return;
	}
	if (Origin == EOrigin::Standalone)
	{
		if (!IsActive() || !InRange(Source, Locked.Get()) ||
			!CommitAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo()))
		{
			Finish();
			return;
		}
		Source.Face(*Locked.Get());
	}
	else if (Origin == EOrigin::Counter)
	{
		const auto* Spec = Source.FindGranted(UTDGA_RiotSuit::StaticClass());
		if (!Spec || !HasBashTarget(Source) || Source.HasStatus(TDSineva::CounterLock))
		{
			Finish();
			return;
		}
		const float Lock = CastChecked<UTDGA_RiotSuit>(Spec->Ability)->CounterCooldown;
		if (Lock > 0.f)
		{
			Source.ApplyStatus(Source, UTDGE_Cooldown::StaticClass(), TDSineva::CounterLock, Lock);
		}
	}
	TArray<UTDCombatComponent*> Downed;
	for (const auto& Weak : Source.GetTargets())
	{
		if (InRange(Source, Weak.Get()) && Source.InCone(*Weak.Get(), ConeDegrees) &&
			Weak->KnockDown(Source, RecoveryTime, KnockbackDistance, KnockbackHeight, KnockbackTime))
		{
			Downed.Add(Weak.Get());
			FGameplayCueParameters Impact;
			Impact.Instigator = Source.GetOwner();
			Impact.RawMagnitude = Weak->Clock(TDCombat::Knockdown).Key;
			Weak->ExecuteGameplayCue(TDSineva::KnockdownCue, Impact);
		}
	}
	// Present only the winning request. The follow-up itself is already part of StrikeGroup.
	FGameplayCueParameters Cue;
	Cue.RawMagnitude = Downed.Num();
	Cue.Location = Source.GetOwner()->GetActorLocation();
	const FGameplayTag Result = Origin == EOrigin::Grapple ? TDSineva::GrappleBashCue :
		Origin == EOrigin::Counter ? TDSineva::CounterCue : TDSineva::BashCue;
	Source.ExecuteGameplayCue(Result, Cue);
	Source.StrikeGroup(Downed, TDCombat::BasicAttack, Source.GetStat(ETDStat::AttackDamage));
	Finish();
}

UTDGA_RiotSuit::UTDGA_RiotSuit()
{
	Slot = TEXT("R");
	Id = TDSineva::Suit;
	bSelf = true;
	bUltimate = true;
}

void UTDGA_RiotSuit::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	const float Seconds = Ranked(Duration);
	Source.ApplyStatus(Source, UTDGE_ArmorMultiplier::StaticClass(), TDSineva::Armored, Seconds, 1.f + Ranked(ArmorBonus));
	Source.ApplyStatus(Source, UTDGE_Duration::StaticClass(), TDCombat::DebuffImmune, Seconds);
}
