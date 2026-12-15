#pragma once

#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "Combat/TDCombatTypes.h"
#include "TDAttributeSet.generated.h"

UCLASS()
class SIMPLETD_API UTDAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	static FGameplayAttribute ForStat(ETDStat Stat);
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual bool PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	// Transient input consumed by PostGameplayEffectExecute, never replicated.
	UPROPERTY()
	FGameplayAttributeData IncomingDamage;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, IncomingDamage)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_MaxHealth, Category="Combat")
	FGameplayAttributeData MaxHealth;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, MaxHealth)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_MaxMana, Category="Combat")
	FGameplayAttributeData MaxMana;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, MaxMana)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_AttackDamage, Category="Combat")
	FGameplayAttributeData AttackDamage;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, AttackDamage)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_AbilityPower, Category="Combat")
	FGameplayAttributeData AbilityPower;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, AbilityPower)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_Armor, Category="Combat")
	FGameplayAttributeData Armor;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, Armor)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_MagicResist, Category="Combat")
	FGameplayAttributeData MagicResist;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, MagicResist)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_ArmorPenPercent, Category="Combat")
	FGameplayAttributeData ArmorPenPercent;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, ArmorPenPercent)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_ArmorPenFlat, Category="Combat")
	FGameplayAttributeData ArmorPenFlat;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, ArmorPenFlat)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_MagicPenPercent, Category="Combat")
	FGameplayAttributeData MagicPenPercent;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, MagicPenPercent)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_MagicPenFlat, Category="Combat")
	FGameplayAttributeData MagicPenFlat;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, MagicPenFlat)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_Tenacity, Category="Combat")
	FGameplayAttributeData Tenacity;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, Tenacity)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_MoveSpeed, Category="Combat")
	FGameplayAttributeData MoveSpeed;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, MoveSpeed)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_AbilityHaste, Category="Combat")
	FGameplayAttributeData AbilityHaste;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, AbilityHaste)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_UltimateHaste, Category="Combat")
	FGameplayAttributeData UltimateHaste;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, UltimateHaste)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_AttackSpeed, Category="Combat")
	FGameplayAttributeData AttackSpeed;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, AttackSpeed)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_AttackRange, Category="Combat")
	FGameplayAttributeData AttackRange;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, AttackRange)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_CritChance, Category="Combat")
	FGameplayAttributeData CritChance;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, CritChance)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_CritDamage, Category="Combat")
	FGameplayAttributeData CritDamage;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, CritDamage)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_LifeSteal, Category="Combat")
	FGameplayAttributeData LifeSteal;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, LifeSteal)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_Omnivamp, Category="Combat")
	FGameplayAttributeData Omnivamp;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, Omnivamp)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_HealthRegen, Category="Combat")
	FGameplayAttributeData HealthRegen;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, HealthRegen)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_ManaRegen, Category="Combat")
	FGameplayAttributeData ManaRegen;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, ManaRegen)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_HealShieldPower, Category="Combat")
	FGameplayAttributeData HealShieldPower;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, HealShieldPower)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_Health, Category="Combat")
	FGameplayAttributeData Health;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_Mana, Category="Combat")
	FGameplayAttributeData Mana;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, Mana)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing=OnRep_Shield, Category="Combat")
	FGameplayAttributeData Shield;
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UTDAttributeSet, Shield)

private:
	void ClampValue(const FGameplayAttribute& Attribute, float& Value) const;

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_MaxMana(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_AttackDamage(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_AbilityPower(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_Armor(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_MagicResist(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_ArmorPenPercent(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_ArmorPenFlat(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_MagicPenPercent(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_MagicPenFlat(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_Tenacity(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_MoveSpeed(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_AbilityHaste(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_UltimateHaste(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_AttackSpeed(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_AttackRange(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_CritChance(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_CritDamage(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_LifeSteal(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_Omnivamp(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_HealthRegen(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_ManaRegen(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_HealShieldPower(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_Mana(const FGameplayAttributeData& Previous);

	UFUNCTION()
	void OnRep_Shield(const FGameplayAttributeData& Previous);
};
