#pragma once

#include "Combat/TDAbility.h"
#include "TDSinevaAbilities.generated.h"

class UTDGE_Bleed;

namespace TDSineva
{
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Armored);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(RearBlock);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Block);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(BashCue);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(CounterCue);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GrappleBashCue);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GrenadeBurst);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GrappleCable);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(KnockdownCue);
}

UCLASS()
class SIMPLETD_API UTDGA_ShieldGuard : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UTDGA_ShieldGuard();
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec) override;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rear Guard")
	float RearAngle = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rear Guard")
	float BlockChance = 0.f;

private:
	bool TryBlock(const FTDHit& Hit);
};

UCLASS()
class SIMPLETD_API UTDGA_BladeGrenade : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDGA_BladeGrenade();
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grenade")
	float ExplosionRadius = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grenade", meta=(ClampMin="0", Units="s"))
	float FlightTime = .45f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grenade")
	TArray<float> Damage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grenade")
	TArray<float> AttackRatio;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grenade")
	TArray<float> BleedRatio;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grenade")
	TSubclassOf<UTDGE_Bleed> BleedEffect;

protected:
	virtual void ExecuteCast(UTDCombatComponent& Source, const FGameplayEventData* Event) override;

private:
	UFUNCTION()
	void Detonate();

	FVector Destination = FVector::ZeroVector;
};

UCLASS()
class SIMPLETD_API UTDGA_Grapple : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDGA_Grapple();
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple")
	float TravelTime = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple")
	float GatherDistance = 0.f;

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;

private:
	UFUNCTION()
	void OnArrival();
	virtual void ExecuteCast(UTDCombatComponent& Source, const FGameplayEventData* Event) override;
};

UCLASS()
class SIMPLETD_API UTDGA_ShieldBash : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDGA_ShieldBash();
	virtual UTDCombatComponent* SelectAutomaticTarget(const UTDCombatComponent& Source) const override;
	enum class EOrigin : uint8 { None, Standalone, Counter, Grapple };
	void Request(EOrigin Origin);
	bool HasBashTarget(const UTDCombatComponent& Source) const;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Bash", meta=(ClampMin="0", Units="s"))
	float RecoveryTime = 2.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Bash", meta=(ClampMin="0", Units="cm"))
	float KnockbackDistance = 155.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Bash", meta=(ClampMin="0", Units="cm"))
	float KnockbackHeight = 170.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Bash", meta=(ClampMin="0", Units="s"))
	float KnockbackTime = 1.f;

protected:
	virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
		FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec) override;

private:
	void ResolveBash();
	EOrigin Pending = EOrigin::None;
	FTimerHandle ResolveTimer;
};

UCLASS()
class SIMPLETD_API UTDGA_RiotSuit : public UTDAbility
{
	GENERATED_BODY()

public:
	UTDGA_RiotSuit();
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Riot Suit")
	TArray<float> Duration;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Riot Suit")
	TArray<float> ArmorBonus;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Riot Suit")
	float FrontAngle = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Riot Suit")
	TArray<float> BlockChance;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Riot Suit")
	float CounterChance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Riot Suit")
	float CounterCooldown = 0.f;

protected:
	virtual void Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets) override;
};
