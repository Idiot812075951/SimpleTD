#pragma once

#include "Abilities/GameplayAbility.h"
#include "NativeGameplayTags.h"
#include "TDGA_Bleed.generated.h"

class UTDGE_Bleed;
class UTDCombatComponent;

namespace TDHeroEvent
{
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(ApplyBleed);
}

// Triggered only by a qualifying hit event. No input slot, active cast or cooldown.
UCLASS()
class SIMPLETD_API UTDGA_Bleed : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UTDGA_Bleed();

	void GrantRage(UTDCombatComponent& Source, int32 Level) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hemorrhage")
	TSubclassOf<UTDGE_Bleed> BleedEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hemorrhage")
	TArray<float> DamagePerStack;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hemorrhage")
	float BonusADRatio = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hemorrhage")
	TArray<float> RageAD;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hemorrhage")
	float RageDuration = 0.f;

protected:
	virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
		FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event) override;
};
