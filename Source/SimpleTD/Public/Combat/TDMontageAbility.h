#pragma once

#include "Combat/TDAbility.h"
#include "TDMontageAbility.generated.h"

class UAnimMontage;

// The server selects the montage and rate once. Only its notify track can resolve gameplay.
UCLASS(Abstract)
class SIMPLETD_API UTDMontageAbility : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDMontageAbility();
	virtual bool PrepareCast(const UTDCombatComponent& Source, FGameplayEventData& Data) const override;

protected:
	UPROPERTY(EditDefaultsOnly, Category="Animation")
	TSoftObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditDefaultsOnly, Category="Presentation", meta=(Categories="GameplayCue"))
	FGameplayTag WindupCue;
	virtual const TSoftObjectPtr<UAnimMontage>& SelectMontage(const UTDCombatComponent& Source) const;
	virtual FGameplayTag SelectWindupCue(const UTDCombatComponent& Source) const { return WindupCue; }
	virtual void ExecuteCast(UTDCombatComponent& Source, const FGameplayEventData* Event) override;
	virtual void EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
		FGameplayAbilityActivationInfo Activation, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	void Listen(FGameplayTag Tag);

	UFUNCTION()
	void OnTimingEvent(FGameplayEventData Payload);

	UFUNCTION()
	void OnCompleted();

	UFUNCTION()
	void OnInterrupted();

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> PlayingMontage;

	bool bImpacted = false;
};
