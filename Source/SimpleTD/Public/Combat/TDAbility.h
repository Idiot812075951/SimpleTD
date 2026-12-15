#pragma once

#include "Abilities/GameplayAbility.h"
#include "Combat/TDCombatTypes.h"
#include "TDAbility.generated.h"

UENUM(BlueprintType)
enum class ETDTargetOrder : uint8
{
	Nearest, HighestHealth, LowestHealth, HighestAttackDamage, HighestRank
};

UCLASS(Abstract, Blueprintable)
class SIMPLETD_API UTDAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UTDAbility();

	UPROPERTY(EditDefaultsOnly, Category="Combat")
	FName Slot;

	UPROPERTY(EditDefaultsOnly, Category="Combat")
	FGameplayTag Id;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	ETDTargetOrder TargetOrder = ETDTargetOrder::Nearest;

	static float AtLevel(const TArray<float>& Values, int32 Level);
	float Ranked(const TArray<float>& Values) const { return AtLevel(Values, GetAbilityLevel()); }
	float CostAt(int32 Level) const { return AtLevel(ManaCost, Level); }
	virtual bool CanCancelWithInput() const { return false; }
	float CooldownAt(const UTDCombatComponent& Source, int32 Level) const;
	bool IsBasicAttack() const { return bAttack; }
	float GetRange() const { return Range; }
	virtual bool PrepareCast(const UTDCombatComponent& Source, FGameplayEventData& Data) const { return true; }
	virtual UTDCombatComponent* SelectAutomaticTarget(const UTDCombatComponent& Source) const;
	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* RelevantTags) const override;
	virtual const FGameplayTagContainer* GetCooldownTags() const override;
	virtual void ApplyCooldown(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
		FGameplayAbilityActivationInfo Activation) const override;
	virtual bool CheckCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
		FGameplayTagContainer* RelevantTags) const override;
	virtual void ApplyCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
		FGameplayAbilityActivationInfo Activation) const override;

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat", meta=(ClampMin="0"))
	float Range = 300.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat", meta=(ClampMin="0"))
	TArray<float> CooldownSeconds;

	UPROPERTY(EditDefaultsOnly, Category="Combat")
	TArray<float> ManaCost;

	// Ability-specific reactions subscribe via GAS GameplayEvent triggers.
	UPROPERTY(EditDefaultsOnly, Category="Combat")
	FGameplayTagContainer HitEvents;

	UPROPERTY(EditDefaultsOnly, Category="Presentation", meta=(Categories="GameplayCue"))
	FGameplayTag ImpactCue;

	UPROPERTY(EditDefaultsOnly, Category="Combat", meta=(ClampMin="0", ClampMax="360"))
	float ConeDegrees = 360.f;

	bool bAttack = false;
	bool bUltimate = false;
	bool bArea = false;
	bool bSelf = false;

	virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
		FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event) override;
	virtual void EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
		FGameplayAbilityActivationInfo Activation, bool bReplicateEndAbility, bool bWasCancelled) override;
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) {}
	virtual void ExecuteCast(UTDCombatComponent& Source, const FGameplayEventData* Event);
	void Contact();
	void Finish();
	TWeakObjectPtr<UTDCombatComponent> Locked;
	virtual bool AcceptTarget(const UTDCombatComponent& Target) const { return true; }
	virtual bool AcceptAutoTarget(const UTDCombatComponent& Source, const UTDCombatComponent& Target) const { return true; }
	bool InRange(const UTDCombatComponent& Source, const UTDCombatComponent* Target) const;
	FTDDamageResult Hit(UTDCombatComponent& Source, UTDCombatComponent& Target, float Power, ETDDamageType Type, bool bCanCrit = false) const;

	UTDCombatComponent* FindTarget(const UTDCombatComponent& Source, bool bAuto) const;

private:
	mutable FGameplayTagContainer CooldownTags;
};
