#include "Hero/TDHeroSkills.h"

#include "Hero/TDGA_Bleed.h"

#include "Combat/TDCombatComponent.h"
#include "Combat/TDEffects.h"
#include "Combat/TDAttributeSet.h"
#include "GameFramework/Actor.h"

namespace TDKit
{
	UE_DEFINE_GAMEPLAY_TAG(CueAttack, "GameplayCue.Hero.Attack");
	UE_DEFINE_GAMEPLAY_TAG(CueQ, "GameplayCue.Hero.Q");
	UE_DEFINE_GAMEPLAY_TAG(CueW, "GameplayCue.Hero.W");
	UE_DEFINE_GAMEPLAY_TAG(CueE, "GameplayCue.Hero.E");
	UE_DEFINE_GAMEPLAY_TAG(CueR, "GameplayCue.Hero.R");
	UE_DEFINE_GAMEPLAY_TAG(CueLink, "GameplayCue.Hero.Link");
	UE_DEFINE_GAMEPLAY_TAG(CueHeal, "GameplayCue.Hero.Heal");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Prime, "Ability.Darius.CripplingStrike");
	UE_DEFINE_GAMEPLAY_TAG(Charge, "Effect.Darius.Charge");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Pierce, "Effect.Darius.Penetration");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Apprehend, "Ability.Darius.Apprehend");
	UE_DEFINE_GAMEPLAY_TAG(Finish, "Ability.Darius.Guillotine");
}

UTDGA_Attack::UTDGA_Attack()
{
	Slot = TEXT("Attack");
	Id = TDCombat::BasicAttack;
	bAttack = true;
}

const TSoftObjectPtr<UAnimMontage>& UTDGA_Attack::SelectMontage(const UTDCombatComponent& Source) const
{
	if (AlternateStatus.IsValid() && Source.HasStatus(AlternateStatus) && !AlternateMontage.IsNull())
	{
		return AlternateMontage;
	}
	return Super::SelectMontage(Source);
}

void UTDGA_Attack::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	Hit(Source, *Targets[0], Source.GetStat(ETDStat::AttackDamage), ETDDamageType::Physical);
}

UTDGA_DariusAttack::UTDGA_DariusAttack()
{
	HitEvents.AddTag(TDHeroEvent::ApplyBleed);
}

const TSoftObjectPtr<UAnimMontage>& UTDGA_DariusAttack::SelectMontage(const UTDCombatComponent& Source) const
{
	return Source.HasStatus(TDKit::Charge) ? EmpoweredMontage : Montage;
}

FGameplayTag UTDGA_DariusAttack::SelectWindupCue(const UTDCombatComponent& Source) const
{
	return Source.HasStatus(TDKit::Charge) ? TDKit::CueW : TDKit::CueAttack;
}

void UTDGA_DariusAttack::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	const auto* Spec = Source.FindGranted(UTDGA_Prime::StaticClass());
	if (!Source.HasStatus(TDKit::Charge) || !Spec)
	{
		Super::Impact(Source, Targets);
		return;
	}
	const auto* W = CastChecked<UTDGA_Prime>(Spec->Ability);
	const int32 Level = Spec->Level;
	const float Power = Source.GetStat(ETDStat::AttackDamage) * AtLevel(W->AttackMultiplier, Level);
	UTDCombatComponent& Target = *Targets[0];
	const auto Result = Hit(Source, Target, Power, ETDDamageType::Physical);
	if (!Result.Landed())
	{
		return;
	}
	Source.RemoveEffects(TDKit::Charge, &Source);
	if (Result.bKilled)
	{
		Source.ApplyModToAttribute(UTDAttributeSet::GetManaAttribute(), EGameplayModOp::Additive, W->CostAt(Level));
		Source.ReduceCooldown(W->Slot, W->RefundFraction);
	}
	else
	{
		const float Seconds = W->SlowDuration * (1.f - Target.GetStat(ETDStat::Tenacity));
		if (Seconds > 0.f)
		{
			Target.ApplyStatus(Source, UTDGE_Slow::StaticClass(), TDCombat::Slow, Seconds, 1.f - W->SlowFraction);
		}
	}
}

UTDGA_Prime::UTDGA_Prime()
{
	Slot = TEXT("W");
	Id = TDKit::Prime;
	bSelf = true;
}

bool UTDGA_Prime::AcceptAutoTarget(const UTDCombatComponent& Source, const UTDCombatComponent& Target) const
{
	return !Source.HasStatus(TDKit::Charge);
}

void UTDGA_Prime::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	Source.ApplyStatus(Source, UTDGE_Charge::StaticClass(), TDKit::Charge, ChargeDuration);
}

UTDGA_Apprehend::UTDGA_Apprehend()
{
	Slot = TEXT("E");
	Id = TDKit::Apprehend;
	bArea = true;
	WindupCue = TDKit::CueE;
}

void UTDGA_Apprehend::OnGiveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(Info, Spec);
	if (Info->IsNetAuthority())
	{
		auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
		Source->ApplyStatus(*Source, UTDGE_Pierce::StaticClass(), TDKit::Pierce, 0.f, AtLevel(ArmorPenetration, Spec.Level));
	}
}

void UTDGA_Apprehend::OnRemoveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec)
{
	if (Info->IsNetAuthority())
	{
		auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
		Source->RemoveEffects(TDKit::Pierce, Source);
	}
	Super::OnRemoveAbility(Info, Spec);
}

void UTDGA_Apprehend::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	for (UTDCombatComponent* Target : Targets)
	{
		if (Target->Stagger(Source, AirTime, true))
		{
			const FVector Position = Target->GetOwner()->GetActorLocation();
			Target->LaunchTo(Position, AirTime);
			FGameplayCueParameters Cue;
			Cue.Instigator = Source.GetOwner();
			Cue.EffectCauser = Target->GetOwner();
			Cue.Location = Position;
			Target->ExecuteGameplayCue(TDKit::CueLink, Cue);
		}
	}
}

UTDGA_Finish::UTDGA_Finish()
{
	Slot = TEXT("R");
	Id = TDKit::Finish;
	HitEvents.AddTag(TDHeroEvent::ApplyBleed);
	bUltimate = true;
	WindupCue = TDKit::CueR;
}

float UTDGA_Finish::Damage(const UTDCombatComponent& Source, const UTDCombatComponent& Target, int32 Level) const
{
	const int32 Stacks = Target.GetStacks(TDStatus::Bleed, &Source);
	return (AtLevel(BaseDamage, Level) + BonusADRatio * Source.BonusAD()) * (1.f + DamagePerStack * Stacks);
}

bool UTDGA_Finish::AcceptTarget(const UTDCombatComponent& Target) const
{
	return UTDGE_BloodRage::CanTriggerFrom(Target.GetRank());
}

bool UTDGA_Finish::AcceptAutoTarget(const UTDCombatComponent& Source, const UTDCombatComponent& Target) const
{
	const FTDVitals Vitals = Target.GetVitals();
	const auto* Spec = Source.FindAbilitySpecFromClass(GetClass());
	return Spec && Vitals.Health + Vitals.Shield <= Damage(Source, Target, Spec->Level);
}

void UTDGA_Finish::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	UTDCombatComponent& Target = *Targets[0];
	if (Hit(Source, Target, Damage(Source, Target, GetAbilityLevel()), ETDDamageType::True).bKilled)
	{
		Source.RemoveEffects(Id, &Source);
		if (const auto* Spec = Source.FindGranted(UTDGA_Bleed::StaticClass()))
		{
			CastChecked<UTDGA_Bleed>(Spec->Ability)->GrantRage(Source, Spec->Level);
		}
	}
}
