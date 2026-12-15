#include "Combat/TDEffects.h"

#include "Combat/TDAttributeSet.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"

namespace TDStatus
{
	UE_DEFINE_GAMEPLAY_TAG(Bleed, "Effect.Hero.Bleed");
	UE_DEFINE_GAMEPLAY_TAG(BloodRage, "Effect.Hero.BloodRage");
}

namespace
{
	void StackBySource(UGameplayEffect& Effect, int32 Limit)
	{
		// UE 5.8 exposes SetStackingType only to editor builds.
		PRAGMA_DISABLE_DEPRECATION_WARNINGS
		Effect.StackingType = EGameplayEffectStackingType::AggregateBySource;
		PRAGMA_ENABLE_DEPRECATION_WARNINGS
		Effect.StackLimitCount = Limit;
		Effect.StackPeriodResetPolicy = EGameplayEffectStackingPeriodPolicy::NeverReset;
	}

	void AddScaledModifier(UGameplayEffect& Effect, FGameplayAttribute Attribute,
		EGameplayModOp::Type Op = EGameplayModOp::Additive)
	{
		FSetByCallerFloat Value;
		Value.DataTag = TDCombat::Strength;
		auto& Modifier = Effect.Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = Op;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Value);
	}

	void AddStatModifier(UGameplayEffect& Effect, FGameplayAttribute Attribute, float Value,
		EGameplayModOp::Type Op = EGameplayModOp::Additive)
	{
		FGameplayModifierInfo& Modifier = Effect.Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = Op;
		Modifier.ModifierMagnitude = FScalableFloat(Value);
	}
}

UTDGE_Damage::UTDGE_Damage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	FSetByCallerFloat Power;
	Power.DataTag = TDCombat::Power;
	FGameplayModifierInfo& Modifier = Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UTDAttributeSet::GetIncomingDamageAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Power);
}

UTDGE_Heal::UTDGE_Heal()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	FSetByCallerFloat Amount;
	Amount.DataTag = TDCombat::Healing;
	FGameplayModifierInfo& Modifier = Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UTDAttributeSet::GetHealthAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Amount);
}

UTDGE_Bleed::UTDGE_Bleed()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FScalableFloat(5.f);
	Period = FScalableFloat(1.f);
	bExecutePeriodicEffectOnApplication = false;
	StackBySource(*this, 5);
}

UTDGE_Burn::UTDGE_Burn()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FScalableFloat(3.f);
	Period = FScalableFloat(1.f);
	bExecutePeriodicEffectOnApplication = false;
	StackBySource(*this, 3);
}

UTDGE_Duration::UTDGE_Duration()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FScalableFloat(1.f);
}

bool UTDGE_BloodRage::CanTriggerFrom(ETDUnitRank Rank)
{
	return Rank == ETDUnitRank::Elite || Rank == ETDUnitRank::Boss;
}

UTDGE_BloodRage::UTDGE_BloodRage()
{
	StackBySource(*this, 1);
	AddScaledModifier(*this, UTDAttributeSet::GetAttackDamageAttribute());
}

UTDGE_Slow::UTDGE_Slow()
{
	StackBySource(*this, 1);
	AddScaledModifier(*this, UTDAttributeSet::GetMoveSpeedAttribute(), EGameplayModOp::Multiplicitive);
}

UTDGE_AttackSpeed::UTDGE_AttackSpeed()
{
	StackBySource(*this, 1);
	AddScaledModifier(*this, UTDAttributeSet::GetAttackSpeedAttribute());
}

UTDGE_ArmorMultiplier::UTDGE_ArmorMultiplier()
{
	StackBySource(*this, 1);
	AddScaledModifier(*this, UTDAttributeSet::GetArmorAttribute(), EGameplayModOp::Multiplicitive);
}

UTDGE_Charge::UTDGE_Charge()
{
	StackBySource(*this, 1);
}

UTDGE_Mark::UTDGE_Mark()
{
	StackBySource(*this, 1);
}

UTDGE_Stagger::UTDGE_Stagger()
{
	auto* Tags = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("ControlTags"));
	GEComponents.Add(Tags);
	FInheritedTagContainer Grants;
	Grants.Added.AddTag(TDCombat::BlockMovement);
	Grants.Added.AddTag(TDCombat::BlockAttacks);
	Grants.Added.AddTag(TDCombat::BlockAbilities);
	Tags->SetAndApplyTargetTagChanges(Grants);
}

UTDGE_PeriodicImmunity::UTDGE_PeriodicImmunity()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	auto* Tags = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("ImmunityTags"));
	GEComponents.Add(Tags);
	FInheritedTagContainer Grants;
	Grants.Added.AddTag(TDCombat::DotImmune);
	Tags->SetAndApplyTargetTagChanges(Grants);
}

UTDGE_Penetration::UTDGE_Penetration()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	// Compose two penetration sources as 1 - (1 - base) * (1 - gear).
	AddStatModifier(*this, UTDAttributeSet::GetArmorPenPercentAttribute(), .25f);
	AddStatModifier(*this, UTDAttributeSet::GetArmorPenPercentAttribute(), .8f, EGameplayModOp::Multiplicitive);
	AddStatModifier(*this, UTDAttributeSet::GetArmorPenFlatAttribute(), 14.f);
}

UTDGE_Pierce::UTDGE_Pierce()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	AddScaledModifier(*this, UTDAttributeSet::GetArmorPenPercentAttribute());
}

UTDGE_Ring::UTDGE_Ring()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	AddStatModifier(*this, UTDAttributeSet::GetAbilityPowerAttribute(), 40.f);
}

UTDGE_Shred::UTDGE_Shred()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	AddStatModifier(*this, UTDAttributeSet::GetMagicResistAttribute(), -40.f);
}

UTDGE_Shared::UTDGE_Shared()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	AddStatModifier(*this, UTDAttributeSet::GetAttackDamageAttribute(), 10.f);
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	StackingType = EGameplayEffectStackingType::AggregateByTarget;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	StackLimitCount = 2;
}

UTDGE_Independent::UTDGE_Independent()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	AddStatModifier(*this, UTDAttributeSet::GetAttackDamageAttribute(), 10.f);
}
