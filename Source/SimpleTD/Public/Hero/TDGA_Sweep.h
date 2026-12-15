#pragma once

#include "Combat/TDMontageAbility.h"
#include "TDGA_Sweep.generated.h"

UCLASS()
class SIMPLETD_API UTDGA_Sweep : public UTDMontageAbility
{
	GENERATED_BODY()

public:
	UTDGA_Sweep();

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Decimate")
	TArray<float> BaseDamage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Decimate")
	TArray<float> AttackDamageRatio;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Decimate")
	float HealingPerEnemy = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Decimate")
	float MaxHealing = 0.f;

};
