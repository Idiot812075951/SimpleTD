#include "Combat/TDAbility.h"

#include "Combat/TDAttributeSet.h"
#include "Combat/TDCombatComponent.h"
#include "Combat/TDEffects.h"
#include "Engine/World.h"

float UTDAbility::AtLevel(const TArray<float>& Values, int32 Level)
{
	return Values.IsEmpty() ? 0.f : Values[FMath::Clamp(Level, 1, Values.Num()) - 1];
}

UTDAbility::UTDAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	ActivationOwnedTags.AddTag(TDCombat::Casting);
	ActivationBlockedTags.AddTag(TDCombat::Casting);
	SetAssetTags(FGameplayTagContainer(TDCombat::Action));
}

bool UTDAbility::InRange(const UTDCombatComponent& Source, const UTDCombatComponent* Target) const
{
	const float StatRange = bAttack ? Source.GetStat(ETDStat::AttackRange) : 0.f;
	const float Reach = StatRange > 0.f ? StatRange : Range;
	return IsValid(Target) && Target->IsTargetable() && AcceptTarget(*Target) &&
		FVector::DistSquared2D(Source.GetOwner()->GetActorLocation(), Target->GetOwner()->GetActorLocation()) <= Reach * Reach;
}

UTDCombatComponent* UTDAbility::FindTarget(const UTDCombatComponent& Source, bool bAuto) const
{
	if (!bAuto && Source.RequestedTarget.IsValid() && !bArea)
	{
		return InRange(Source, Source.RequestedTarget.Get()) ? Source.RequestedTarget.Get() : nullptr;
	}
	UTDCombatComponent* Best = nullptr;
	double BestDistance = TNumericLimits<double>::Max();
	float BestScore = -TNumericLimits<float>::Max();
	for (const auto& Weak : Source.GetTargets())
	{
		UTDCombatComponent* Unit = Weak.Get();
		if (!InRange(Source, Unit) || (bAuto && !AcceptAutoTarget(Source, *Unit)))
		{
			continue;
		}
		if (!bAuto && Unit == Source.RequestedTarget.Get())
		{
			return Unit;
		}
		const double Distance = FVector::DistSquared2D(Source.GetOwner()->GetActorLocation(), Unit->GetOwner()->GetActorLocation());
		float Score = 0.f;
		if (bAuto)
		{
			switch (TargetOrder)
			{
			case ETDTargetOrder::HighestHealth: Score = Unit->GetVitals().Health; break;
			case ETDTargetOrder::LowestHealth: Score = -Unit->GetVitals().Health; break;
			case ETDTargetOrder::HighestAttackDamage: Score = Unit->GetStat(ETDStat::AttackDamage); break;
			case ETDTargetOrder::HighestRank: Score = static_cast<float>(Unit->GetRank()); break;
			case ETDTargetOrder::Nearest: break;
			}
		}
		if (Score > BestScore || (Score == BestScore && Distance < BestDistance))
		{
			BestScore = Score;
			BestDistance = Distance;
			Best = Unit;
		}
	}
	return Best;
}

UTDCombatComponent* UTDAbility::SelectAutomaticTarget(const UTDCombatComponent& Source) const
{
	return FindTarget(Source, true);
}

bool UTDAbility::CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* RelevantTags) const
{
	const auto* Source = Cast<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
	if (!Source || !Source->IsAlive() || !Super::CanActivateAbility(Handle, Info, SourceTags, TargetTags, RelevantTags))
	{
		return false;
	}
	return !Source->HasStatus(bAttack ? TDCombat::BlockAttacks : TDCombat::BlockAbilities) &&
		(bSelf || FindTarget(*Source, false));
}

const FGameplayTagContainer* UTDAbility::GetCooldownTags() const
{
	if (CooldownSeconds.IsEmpty() || !Id.IsValid())
	{
		return nullptr;
	}
	if (!CooldownTags.HasTagExact(Id))
	{
		CooldownTags = FGameplayTagContainer(Id);
	}
	return &CooldownTags;
}

float UTDAbility::CooldownAt(const UTDCombatComponent& Source, int32 Level) const
{
	const float Haste = Source.GetStat(ETDStat::AbilityHaste) + (bUltimate ? Source.GetStat(ETDStat::UltimateHaste) : 0.f);
	const float Bonus = bAttack ? Source.GetStat(ETDStat::AttackSpeed) : Haste / 100.f;
	return AtLevel(CooldownSeconds, Level) / (1.f + Bonus);
}

void UTDAbility::ApplyCooldown(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayAbilityActivationInfo Activation) const
{
	auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
	const float Duration = CooldownAt(*Source, GetAbilityLevel(Handle, Info));
	if (Duration > 0.f)
	{
		Source->ApplyStatus(*Source, UTDGE_Cooldown::StaticClass(), Id, Duration);
	}
}

bool UTDAbility::CheckCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayTagContainer* RelevantTags) const
{
	return Info->AbilitySystemComponent->GetNumericAttribute(UTDAttributeSet::GetManaAttribute()) >= CostAt(GetAbilityLevel(Handle, Info));
}

void UTDAbility::ApplyCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayAbilityActivationInfo Activation) const
{
	const float Cost = CostAt(GetAbilityLevel(Handle, Info));
	if (Cost > 0.f)
	{
		Info->AbilitySystemComponent->ApplyModToAttribute(UTDAttributeSet::GetManaAttribute(), EGameplayModOp::Additive, -Cost);
	}
}

void UTDAbility::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event)
{
	auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
	// Native TryActivateAbility calls can arrive without an activation event.
	FGameplayEventData LocalCast;
	if (!Event)
	{
		if (!PrepareCast(*Source, LocalCast))
		{
			EndAbility(Handle, Info, Activation, true, true);
			return;
		}
		Event = &LocalCast;
	}
	if (Info->IsNetAuthority())
	{
		Locked = bSelf ? Source : FindTarget(*Source, false);
		if (!Locked.IsValid() || !CommitAbility(Handle, Info, Activation))
		{
			EndAbility(Handle, Info, Activation, true, true);
			return;
		}
		if (!bSelf)
		{
			Source->Face(*Locked.Get());
		}
	}
	ExecuteCast(*Source, Event);
}

void UTDAbility::ExecuteCast(UTDCombatComponent& Source, const FGameplayEventData* Event)
{
	Contact();
	Finish();
}

void UTDAbility::Contact()
{
	auto* Source = Cast<UTDCombatComponent>(GetAbilitySystemComponentFromActorInfo());
	if (!IsActive() || !Source || !Source->IsOwnerActorAuthoritative() || !Source->IsAlive() ||
		Source->HasStatus(bAttack ? TDCombat::BlockAttacks : TDCombat::BlockAbilities))
	{
		return;
	}
	TArray<UTDCombatComponent*> Hits;
	if (bArea)
	{
		for (const auto& Weak : Source->GetTargets())
		{
			if (InRange(*Source, Weak.Get()) && Source->InCone(*Weak.Get(), ConeDegrees))
			{
				Hits.Add(Weak.Get());
			}
		}
		if (const int32 Index = Hits.IndexOfByKey(Locked.Get()); Index > 0)
		{
			Hits.Swap(0, Index);
		}
	}
	else if (bSelf || InRange(*Source, Locked.Get()))
	{
		// Another tower may have displaced the victim during this attack's windup.
		if (bAttack && !bSelf)
		{
			Source->Face(*Locked.Get());
		}
		Hits.Add(Locked.Get());
	}
	if (!Hits.IsEmpty())
	{
		Impact(*Source, Hits);
	}
}

void UTDAbility::Finish()
{
	if (IsActive())
	{
		K2_EndAbility();
	}
}

void UTDAbility::EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayAbilityActivationInfo Activation, bool bReplicateEndAbility, bool bWasCancelled)
{
	Locked.Reset();
	Super::EndAbility(Handle, Info, Activation, bReplicateEndAbility, bWasCancelled);
}

FTDDamageResult UTDAbility::Hit(UTDCombatComponent& Source, UTDCombatComponent& Target, float Power, ETDDamageType Type, bool bCanCrit) const
{
	if (bCanCrit && Type == ETDDamageType::Physical)
	{
		Power = Source.RollCritical(Power);
	}
	const FTDDamageResult Result = bAttack ? Source.Strike(Target, Id, Power) :
		Target.ApplyHit(Source.MakeHit(Power, Type, Id));
	if (Result.Landed())
	{
		if (Target.IsAlive() && !HitEvents.IsEmpty())
		{
			FGameplayEventData Payload;
			Payload.Instigator = Source.GetOwner();
			Payload.Target = Target.GetOwner();
			Payload.EventMagnitude = Result.HealthLost;
			for (const FGameplayTag& Event : HitEvents)
			{
				Payload.EventTag = Event;
				Source.HandleGameplayEvent(Event, &Payload);
			}
		}
		if (ImpactCue.IsValid())
		{
			FGameplayCueParameters Cue;
			Cue.Location = Target.GetOwner()->GetActorLocation();
			Cue.Instigator = Source.GetOwner();
			Cue.EffectCauser = Source.GetOwner();
			Cue.AggregatedSourceTags.AddTag(Id);
			Cue.RawMagnitude = Result.bKilled ? 1.f : 0.f;
			Target.ExecuteGameplayCue(ImpactCue, Cue);
		}
	}
	return Result;
}
