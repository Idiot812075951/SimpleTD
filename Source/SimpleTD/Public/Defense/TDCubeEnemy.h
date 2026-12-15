#pragma once

#include "AbilitySystemInterface.h"
#include "Combat/TDAbility.h"
#include "GameFramework/Actor.h"
#include "GameplayCueInterface.h"
#include "TDCubeEnemy.generated.h"

class ATDDefenseTower;
UCLASS()
class SIMPLETD_API UTDGA_EnemyStrike : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDGA_EnemyStrike();

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;
};

UCLASS()
class SIMPLETD_API ATDCubeEnemy : public AActor, public IAbilitySystemInterface, public IGameplayCueInterface
{
	GENERATED_BODY()

public:
	ATDCubeEnemy();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void GameplayCueDefaultHandler(EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void StartApproach(ATDDefenseTower& InGoal, int32 Wave, ETDUnitRank Rank = ETDUnitRank::Normal, bool bIsRunner = false, float AttackMultiplier = 1.f);
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UTDCombatComponent* GetCombat() const { return Combat; }
	bool IsWindingUp() const { return StrikeAt > 0.; }
	bool IsRunner() const { return bRunner; }
	bool IsApproaching() const;
	static constexpr float Windup = .57f;
	static constexpr float CorpseSeconds = 1.25f;
	static double CenterHeight(ETDUnitRank Rank);

private:
	void Interrupt();
	void Die(const struct FTDHit& Hit, const struct FTDDamageResult& Result);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTDCombatComponent> Combat;

	UPROPERTY(Replicated)
	TWeakObjectPtr<ATDDefenseTower> Goal;

	UPROPERTY(Replicated)
	bool bRunner = false;

	UPROPERTY(Replicated)
	double StrikeAt = 0.;
};
