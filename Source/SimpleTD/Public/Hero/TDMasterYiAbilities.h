#pragma once

#include "Combat/TDAbility.h"
#include "TDMasterYiAbilities.generated.h"

UCLASS()
class SIMPLETD_API UTDGA_DoubleStrike : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UTDGA_DoubleStrike();
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec) override;
	void BuildStack();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Double Strike")
	int32 AttacksRequired = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Double Strike")
	float AttackRatio = 0.f;

private:
	void OnAttack(UTDCombatComponent& Target, bool bExtra);
	int32 Stacks = 0;
};

// Both channels suspend Wuju Style and Highlander for exactly the time spent casting.
UCLASS(Abstract)
class SIMPLETD_API UTDGA_YiChannel : public UTDAbility
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Channel")
	float Duration = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Channel")
	int32 Pulses = 1;

protected:
	virtual void ExecuteCast(UTDCombatComponent& Source, const FGameplayEventData* Event) override;
	virtual void EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
		FGameplayAbilityActivationInfo Activation, bool bReplicateEndAbility, bool bWasCancelled) override;
	virtual void OnPulse(UTDCombatComponent& Source, int32 Index) {}
	virtual void OnStop(UTDCombatComponent& Source) {}

private:
	UFUNCTION()
	void Pulse(int32 Index);

	double PausedUntil = 0.;
};

UCLASS()
class SIMPLETD_API UTDGA_AlphaStrike : public UTDGA_YiChannel
{
	GENERATED_BODY()

public:
	UTDGA_AlphaStrike();
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec) override;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Alpha Strike")
	TArray<float> Damage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Alpha Strike")
	float AttackRatio = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Alpha Strike")
	float OnHitRatio = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Alpha Strike")
	float RepeatRatio = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Alpha Strike")
	float AttackCooldownReduction = 0.f;

protected:
	virtual void OnPulse(UTDCombatComponent& Source, int32 Index) override;
	virtual void OnStop(UTDCombatComponent& Source) override;

private:
	void ReduceOnAttack(UTDCombatComponent& Target, bool bExtra);
	TSet<TWeakObjectPtr<UTDCombatComponent>> Struck;
};

UCLASS()
class SIMPLETD_API UTDGA_Meditate : public UTDGA_YiChannel
{
	GENERATED_BODY()

public:
	UTDGA_Meditate();
	virtual bool CanCancelWithInput() const override { return true; }
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Meditate")
	TArray<float> Healing;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Meditate")
	float AbilityPowerRatio = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Meditate")
	float MissingHealthBonus = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Meditate")
	float InitialReduction = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Meditate")
	float InitialDuration = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Meditate")
	TArray<float> Reduction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Meditate")
	float LingeringDuration = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Meditate")
	int32 PulsesPerStack = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Meditate")
	float AutoHealthThreshold = 0.f;

protected:
	virtual bool AcceptAutoTarget(const UTDCombatComponent& Source, const UTDCombatComponent& Target) const override;
	virtual void OnPulse(UTDCombatComponent& Source, int32 Index) override;
	virtual void OnStop(UTDCombatComponent& Source) override;

private:
	UFUNCTION()
	void EndInitialGuard();
	FActiveGameplayEffectHandle Guard;
};

UCLASS()
class SIMPLETD_API UTDGA_WujuStyle : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDGA_WujuStyle();
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec) override;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wuju Style")
	float Duration = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wuju Style")
	TArray<float> Damage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wuju Style")
	float BonusADRatio = 0.f;

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;

private:
	void ApplyBonus(UTDCombatComponent& Target, float Efficiency);
};

UCLASS()
class SIMPLETD_API UTDGA_Highlander : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDGA_Highlander();
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec) override;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Highlander")
	float Duration = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Highlander")
	TArray<float> AttackSpeed;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Highlander")
	float Extension = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Highlander")
	float CooldownRefund = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Highlander")
	TArray<FName> RefundSlots;

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;

private:
	void OnTakedown(ETDUnitRank Rank);
};
