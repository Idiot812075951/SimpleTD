#pragma once

#include "Combat/TDMontageAbility.h"
#include "TDHeroSkills.generated.h"

namespace TDKit
{
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Charge);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Finish);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(CueAttack);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(CueQ);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(CueW);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(CueE);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(CueR);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(CueLink);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(CueHeal);
}

UCLASS()
class SIMPLETD_API UTDGA_Attack : public UTDMontageAbility
{
	GENERATED_BODY()

public:
	UTDGA_Attack();

	UPROPERTY(EditDefaultsOnly, Category="Attack")
	FGameplayTag AlternateStatus;

	UPROPERTY(EditDefaultsOnly, Category="Attack")
	TSoftObjectPtr<UAnimMontage> AlternateMontage;

protected:
	virtual const TSoftObjectPtr<UAnimMontage>& SelectMontage(const UTDCombatComponent& Source) const override;
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;
};

UCLASS()
class SIMPLETD_API UTDGA_DariusAttack : public UTDGA_Attack
{
	GENERATED_BODY()

public:
	UTDGA_DariusAttack();

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;
	virtual const TSoftObjectPtr<UAnimMontage>& SelectMontage(const UTDCombatComponent& Source) const override;
	virtual FGameplayTag SelectWindupCue(const UTDCombatComponent& Source) const override;

private:
	UPROPERTY(EditDefaultsOnly, Category="Animation")
	TSoftObjectPtr<UAnimMontage> EmpoweredMontage;
};

UCLASS()
class SIMPLETD_API UTDGA_Prime : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDGA_Prime();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Crippling Strike")
	TArray<float> AttackMultiplier;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Crippling Strike")
	float ChargeDuration = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Crippling Strike")
	float SlowDuration = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Crippling Strike")
	float SlowFraction = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Crippling Strike")
	float RefundFraction = 0.f;

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;
	virtual bool AcceptAutoTarget(const UTDCombatComponent& Source, const UTDCombatComponent& Target) const override;
};

UCLASS()
class SIMPLETD_API UTDGA_Apprehend : public UTDMontageAbility
{
	GENERATED_BODY()

public:
	UTDGA_Apprehend();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Apprehend")
	TArray<float> ArmorPenetration;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Apprehend")
	float AirTime = 0.f;

	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec) override;

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;
};

UCLASS()
class SIMPLETD_API UTDGA_Finish : public UTDMontageAbility
{
	GENERATED_BODY()

public:
	UTDGA_Finish();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Guillotine")
	TArray<float> BaseDamage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Guillotine")
	float BonusADRatio = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Guillotine")
	float DamagePerStack = 0.f;

	float Damage(const UTDCombatComponent& Source, const UTDCombatComponent& Target, int32 Level) const;
	virtual bool AcceptTarget(const UTDCombatComponent& Target) const override;

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;
	virtual bool AcceptAutoTarget(const UTDCombatComponent& Source, const UTDCombatComponent& Target) const override;
};
