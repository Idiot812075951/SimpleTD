#include "Hero/TDGA_Bleed.h"

#include "AbilitySystemGlobals.h"
#include "Combat/TDAbility.h"
#include "Combat/TDCombatComponent.h"
#include "Combat/TDEffects.h"

namespace TDHeroEvent
{
	UE_DEFINE_GAMEPLAY_TAG(ApplyBleed, "Event.Hit.ApplyBleed");
}

UTDGA_Bleed::UTDGA_Bleed()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	FAbilityTriggerData& Trigger = AbilityTriggers.AddDefaulted_GetRef();
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	Trigger.TriggerTag = TDHeroEvent::ApplyBleed;
}

void UTDGA_Bleed::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event)
{
	auto* Source = Cast<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
	auto* Target = Event && Event->Target ? Cast<UTDCombatComponent>(
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Event->Target.Get())) : nullptr;
	if (!Source || !Target || !Source->IsAlive() || !Target->IsAlive() || Source == Target ||
		Event->EventTag != TDHeroEvent::ApplyBleed || !CommitAbility(Handle, Info, Activation))
	{
		EndAbility(Handle, Info, Activation, true, true);
		return;
	}

	const auto* Bleed = BleedEffect.GetDefaultObject();
	if (!Bleed || Bleed->Period.GetValueAtLevel(1.f) <= 0.f || Bleed->GetStackLimitCount() < 1)
	{
		EndAbility(Handle, Info, Activation, true, true);
		return;
	}
	const int32 MaxStacks = Bleed->GetStackLimitCount();
	const int32 Added = Source->HasStatus(TDStatus::BloodRage) ? MaxStacks : 1;
	const FGameplayEffectSpec Periodic(Bleed, Source->MakeEffectContext(), 1.f);
	const float Total = UTDAbility::AtLevel(DamagePerStack, GetAbilityLevel()) + Source->BonusAD() * BonusADRatio;
	const float Power = Total / FMath::Max(1, FMath::RoundToInt(Periodic.GetDuration() / Periodic.GetPeriod()));
	Target->ApplyPeriodic(Source->MakeHit(Power, ETDDamageType::Physical, TDStatus::Bleed),
		BleedEffect, TDStatus::Bleed, Added);

	if (Target->GetStacks(TDStatus::Bleed, Source) >= MaxStacks && UTDGE_BloodRage::CanTriggerFrom(Target->GetRank()))
	{
		GrantRage(*Source, GetAbilityLevel());
	}
	EndAbility(Handle, Info, Activation, true, false);
}

void UTDGA_Bleed::GrantRage(UTDCombatComponent& Source, int32 Level) const
{
	Source.ApplyStatus(Source, UTDGE_BloodRage::StaticClass(), TDStatus::BloodRage, RageDuration,
		UTDAbility::AtLevel(RageAD, Level));
}
