#pragma once

#include "AbilitySystemComponent.h"
#include "Combat/TDCombatTypes.h"
#include "TDCombatComponent.generated.h"

class UTDAbility;

DECLARE_MULTICAST_DELEGATE_TwoParams(FTDManualResult, FName, ETDInputResult);

DECLARE_MULTICAST_DELEGATE_OneParam(FTDVitalsChanged, const FTDVitals&);
DECLARE_MULTICAST_DELEGATE(FTDCombatSignal);
DECLARE_MULTICAST_DELEGATE_TwoParams(FTDDamageEvent, const FTDHit&, const FTDDamageResult&);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FTDDirectHitEvent, UTDCombatComponent&, const FTDHit&, const FTDDamageResult&);
DECLARE_MULTICAST_DELEGATE_OneParam(FTDCueEvent, const FGameplayCueParameters&);
DECLARE_MULTICAST_DELEGATE_OneParam(FTDTargetAdded, UTDCombatComponent*);

DECLARE_DELEGATE_RetVal_OneParam(bool, FTDBlockAttack, const FTDHit&);
DECLARE_MULTICAST_DELEGATE_TwoParams(FTDAttackLanded, UTDCombatComponent&, bool /* extra strike */);
DECLARE_MULTICAST_DELEGATE_TwoParams(FTDOnHitEffects, UTDCombatComponent&, float /* efficiency */);
DECLARE_MULTICAST_DELEGATE_OneParam(FTDTakedown, ETDUnitRank);

UCLASS(ClassGroup=(SimpleTD), meta=(BlueprintSpawnableComponent))
class SIMPLETD_API UTDCombatComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UTDCombatComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void OnRemoveAbility(FGameplayAbilitySpec& Spec) override;
	virtual bool GetShouldTick() const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTick) override;

	bool InitializeCombat(const FTDBaseStats& Stats, ETDUnitRank InRank = ETDUnitRank::Normal);
	ETDUnitRank GetRank() const { return Rank; }
	bool IncreaseBaseStat(ETDStat Stat, float Amount);
	float GetStat(ETDStat Stat) const;
	FTDVitals GetVitals() const;
	bool IsAlive() const;
	bool IsTargetable() const { return IsAlive() && !HasStatus(TDCombat::Untargetable); }
	float BonusAD() const { return GetStat(ETDStat::AttackDamage) - StartingAD; }
	void Face(const UTDCombatComponent& Target);
	bool InCone(const UTDCombatComponent& Target, float Degrees, bool bRear = false) const;
	FTDDamageResult Strike(UTDCombatComponent& Target, FGameplayTag Id, float Damage, bool bExtra = false);
	// One attack roll and attack event, with individual mitigation and on-hit effects per victim.
	void StrikeGroup(TConstArrayView<UTDCombatComponent*> Victims, FGameplayTag Id, float Damage);
	float RollCritical(float Power) const;
	void ShiftTime(FGameplayTag Tag, float Seconds);
	void ReduceCooldown(FName Slot, float Fraction, float Seconds = 0.f);
	float EffectStrength(FGameplayTag Tag) const;
	FGameplayAbilitySpec* FindGranted(TSubclassOf<UGameplayAbility> Parent) const;
	bool HasStatus(FGameplayTag Tag) const { return HasMatchingGameplayTag(Tag); }

	FTDHit MakeHit(float Power, ETDDamageType Type, FGameplayTag Ability, ETDHitKind Kind = ETDHitKind::Skill);
	FTDDamageResult ApplyHit(const FTDHit& Hit);
	void ApplyPeriodic(const FTDHit& Hit, TSubclassOf<UGameplayEffect> Effect, FGameplayTag Mark, int32 Stacks = 1);
	void ResolveIncomingDamage(const FGameplayEffectSpec& Spec, float Amount);
	float Heal(float Amount);
	float AddShield(float Amount);

	FActiveGameplayEffectHandle ApplyStatus(UTDCombatComponent& Source, TSubclassOf<UGameplayEffect> Effect,
		FGameplayTag Tag, float Duration = 0.f, float Strength = 0.f);
	float DamageReduction() const;
	bool Stagger(UTDCombatComponent& Source, float Duration, bool bAirborne);
	bool KnockDown(UTDCombatComponent& Source, float RecoverySeconds, float Distance, float Height, float FlightSeconds);
	int32 GetStacks(FGameplayTag Id, const UTDCombatComponent* Source = nullptr) const;
	int32 RemoveEffects(FGameplayTag Id, const UTDCombatComponent* Source = nullptr);
	TPair<float, float> Clock(FGameplayTag Id) const;
	float Cooldown(FName Slot) const;

	bool Grant(TSubclassOf<UGameplayAbility> Class, bool bAuto = false, int32 Level = 1);
	const UTDAbility* FindSlot(FName Slot) const;
	bool TryStart(FName Slot, UTDCombatComponent* Selected = nullptr);
	void RequestManual(FName Slot);
	FTDManualResult OnManualResult;
	bool IsBusy() const { return HasStatus(TDCombat::Casting); }
	bool IsAutomatic(FName Slot) const { return AutomaticSlots.Contains(Slot); }
	void SetAutomatic(FName Slot, bool bEnabled);
	void Track(UTDCombatComponent* Unit);
	const TArray<TWeakObjectPtr<UTDCombatComponent>>& GetTargets() const { return Targets; }
	void LaunchTo(FVector End, float Seconds, float Height = 58.f);

	FTDBlockAttack BlockAttack;
	FTDAttackLanded OnAttackLanded;
	FTDOnHitEffects OnHitEffects;
	FTDTakedown OnTakedown;
	FTDVitalsChanged OnVitalsChanged;
	FTDCombatSignal OnEffectsChanged;
	FTDCombatSignal OnInterrupted;
	FTDCombatSignal OnAutomationChanged;
	FTDDamageEvent OnDamaged;
	FTDDamageEvent OnDeath;
	FTDDirectHitEvent OnDirectHit;
	FTDCueEvent OnCue;
	FTDTargetAdded OnTargetAdded;
	FSimpleMulticastDelegate OnReset;

private:
	friend class UTDAbility;
	FTDDamageResult ResolveStrike(UTDCombatComponent& Target, const FTDHit& Hit);
	bool ApplyControl(UTDCombatComponent& Source, FGameplayTag Tag, float Seconds, float FlightSeconds = 0.f);
	void BindObservers();
	void ChooseAutomatic();
	void ResolveManual(FName Slot);
	FName PendingManual;
	double ManualUntil = 0.;
	void ApplyDamageSpec(const FTDHit& Hit, TSubclassOf<UGameplayEffect> Effect, FGameplayTag Mark, int32 Stacks);
	bool CanWrite() const;
	void EffectsChanged();

	UPROPERTY(Replicated)
	ETDUnitRank Rank = ETDUnitRank::Normal;

	UPROPERTY(ReplicatedUsing=OnRep_AutomaticSlots)
	TArray<FName> AutomaticSlots;

	UFUNCTION()
	void OnRep_AutomaticSlots();

	TArray<TWeakObjectPtr<UTDCombatComponent>> Targets;
	TWeakObjectPtr<UTDCombatComponent> RequestedTarget;
	TSet<TWeakObjectPtr<UTDCombatComponent>> Contributors;
	float StartingAD = 0.f;
	int32 NextSlot = 0;
	bool bBound = false;
	bool bResolvingHit = false;
	FTDDamageResult* DirectResult = nullptr;
	float RegenElapsed = 0.f;
	FVector LaunchStart = FVector::ZeroVector;
	FVector LaunchEnd = FVector::ZeroVector;
	double LaunchTime = 0.;
	float LaunchDuration = 0.f;
	float LaunchHeight = 0.f;
};
