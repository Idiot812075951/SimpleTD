#include "Combat/TDAttributeSet.h"

#include "Combat/TDCombatComponent.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"

FGameplayAttribute UTDAttributeSet::ForStat(ETDStat Stat)
{
	static const FGameplayAttribute Attributes[] = {
		GetMaxHealthAttribute(),
		GetMaxManaAttribute(),
		GetAttackDamageAttribute(),
		GetAbilityPowerAttribute(),
		GetArmorAttribute(),
		GetMagicResistAttribute(),
		GetArmorPenPercentAttribute(),
		GetArmorPenFlatAttribute(),
		GetMagicPenPercentAttribute(),
		GetMagicPenFlatAttribute(),
		GetTenacityAttribute(),
		GetMoveSpeedAttribute(),
		GetAbilityHasteAttribute(),
		GetUltimateHasteAttribute(),
		GetAttackSpeedAttribute(),
		GetAttackRangeAttribute(),
		GetCritChanceAttribute(),
		GetCritDamageAttribute(),
		GetLifeStealAttribute(),
		GetOmnivampAttribute(),
		GetHealthRegenAttribute(),
		GetManaRegenAttribute(),
		GetHealShieldPowerAttribute(),
	};
	static_assert(UE_ARRAY_COUNT(Attributes) == static_cast<int32>(ETDStat::Count));
	return Stat < ETDStat::Count ? Attributes[static_cast<uint8>(Stat)] : FGameplayAttribute();
}

void UTDAttributeSet::ClampValue(const FGameplayAttribute& Attribute, float& Value) const
{
	Value = FMath::Max(0.f, Value);
	if (Attribute == GetHealthAttribute())
	{
		Value = FMath::Min(Value, MaxHealth.GetCurrentValue());
	}
	else if (Attribute == GetManaAttribute())
	{
		Value = FMath::Min(Value, MaxMana.GetCurrentValue());
	}
	else if (Attribute == GetTenacityAttribute())
	{
		Value = FMath::Min(Value, .7f);
	}
	else if (Attribute == GetArmorPenPercentAttribute() || Attribute == GetMagicPenPercentAttribute() ||
		Attribute == GetCritChanceAttribute())
	{
		Value = FMath::Min(Value, 1.f);
	}
}

void UTDAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampValue(Attribute, NewValue);
}

void UTDAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampValue(Attribute, NewValue);
}

bool UTDAttributeSet::PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data)
{
	if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute() &&
		Data.EffectSpec.GetPeriod() > 0.f && Data.Target.HasMatchingGameplayTag(TDCombat::DotImmune))
	{
		return false;
	}
	return Super::PreGameplayEffectExecute(Data);
}

void UTDAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);
	if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute())
	{
		const float Amount = IncomingDamage.GetCurrentValue();
		Data.Target.SetNumericAttributeBase(GetIncomingDamageAttribute(), 0.f);
		if (UTDCombatComponent* Target = Cast<UTDCombatComponent>(&Data.Target))
		{
			Target->ResolveIncomingDamage(Data.EffectSpec, Amount);
		}
	}
}

void UTDAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, MaxMana, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, AttackDamage, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, AbilityPower, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, Armor, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, MagicResist, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, ArmorPenPercent, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, ArmorPenFlat, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, MagicPenPercent, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, MagicPenFlat, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, Tenacity, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, MoveSpeed, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, AbilityHaste, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, UltimateHaste, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, AttackSpeed, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, AttackRange, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, CritChance, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, CritDamage, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, LifeSteal, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, Omnivamp, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, HealthRegen, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, ManaRegen, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, HealShieldPower, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, Mana, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UTDAttributeSet, Shield, COND_None, REPNOTIFY_Always);
}

void UTDAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, MaxHealth, Previous);
}

void UTDAttributeSet::OnRep_MaxMana(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, MaxMana, Previous);
}

void UTDAttributeSet::OnRep_AttackDamage(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, AttackDamage, Previous);
}

void UTDAttributeSet::OnRep_AbilityPower(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, AbilityPower, Previous);
}

void UTDAttributeSet::OnRep_Armor(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, Armor, Previous);
}

void UTDAttributeSet::OnRep_MagicResist(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, MagicResist, Previous);
}

void UTDAttributeSet::OnRep_ArmorPenPercent(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, ArmorPenPercent, Previous);
}

void UTDAttributeSet::OnRep_ArmorPenFlat(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, ArmorPenFlat, Previous);
}

void UTDAttributeSet::OnRep_MagicPenPercent(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, MagicPenPercent, Previous);
}

void UTDAttributeSet::OnRep_MagicPenFlat(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, MagicPenFlat, Previous);
}

void UTDAttributeSet::OnRep_Tenacity(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, Tenacity, Previous);
}

void UTDAttributeSet::OnRep_MoveSpeed(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, MoveSpeed, Previous);
}

void UTDAttributeSet::OnRep_AbilityHaste(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, AbilityHaste, Previous);
}

void UTDAttributeSet::OnRep_UltimateHaste(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, UltimateHaste, Previous);
}

void UTDAttributeSet::OnRep_AttackSpeed(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, AttackSpeed, Previous);
}

void UTDAttributeSet::OnRep_AttackRange(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, AttackRange, Previous);
}

void UTDAttributeSet::OnRep_CritChance(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, CritChance, Previous);
}

void UTDAttributeSet::OnRep_CritDamage(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, CritDamage, Previous);
}

void UTDAttributeSet::OnRep_LifeSteal(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, LifeSteal, Previous);
}

void UTDAttributeSet::OnRep_Omnivamp(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, Omnivamp, Previous);
}

void UTDAttributeSet::OnRep_HealthRegen(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, HealthRegen, Previous);
}

void UTDAttributeSet::OnRep_ManaRegen(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, ManaRegen, Previous);
}

void UTDAttributeSet::OnRep_HealShieldPower(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, HealShieldPower, Previous);
}

void UTDAttributeSet::OnRep_Health(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, Health, Previous);
}

void UTDAttributeSet::OnRep_Mana(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, Mana, Previous);
}

void UTDAttributeSet::OnRep_Shield(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UTDAttributeSet, Shield, Previous);
}
