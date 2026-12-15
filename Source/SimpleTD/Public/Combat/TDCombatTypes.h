#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"
#include "TDCombatTypes.generated.h"

class UTDCombatComponent;

UENUM()
enum class ETDInputResult : uint8
{
	Queued, Activated, Cancelled, Cooldown, Mana, NoTarget, Blocked, Expired
};

namespace TDCombat
{
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Untargetable);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(DebuffImmune);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SlowImmune);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(DisplacementImmune);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(ControlImmune);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Slow);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Strength);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Reduction);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Debuff);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Windup);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(BasicAttack);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(BlockMovement);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(BlockAttacks);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(BlockAbilities);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Power);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Healing);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(ImpactCue);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(DotImmune);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Casting);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Action);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Airborne);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stun);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Knockdown);
}

// Percentages are fractions. Only penetration percentages combine by multiplying remainders.
UENUM(BlueprintType)
enum class ETDStat : uint8
{
	MaxHealth, MaxMana, AttackDamage, AbilityPower, Armor, MagicResist,
	ArmorPenPercent, ArmorPenFlat, MagicPenPercent, MagicPenFlat, Tenacity, MoveSpeed,
	AbilityHaste, UltimateHaste, AttackSpeed, AttackRange, CritChance, CritDamage,
	LifeSteal, Omnivamp, HealthRegen, ManaRegen, HealShieldPower,
	Count
};

UENUM()
enum class ETDUnitRank : uint8
{
	Normal, Elite, Boss
};

using FTDBaseStats = TMap<ETDStat, float>;

enum class ETDDamageType : uint8
{
	Physical, Magic, True
};

enum class ETDHitKind : uint8
{
	BasicAttack, Skill, Periodic, Secondary
};

// Attack-side snapshot. Target mitigation is read again on each application.
struct FTDHit
{
	TWeakObjectPtr<UTDCombatComponent> Source;
	FGameplayTag Ability;
	ETDDamageType Type = ETDDamageType::Physical;
	ETDHitKind Kind = ETDHitKind::Skill;
	float Power = 0.f;
	float PenPercent = 0.f;
	float PenFlat = 0.f;
};

struct FTDDamageResult
{
	float Absorbed = 0.f;
	float HealthLost = 0.f;
	bool bKilled = false;

	bool Landed() const { return Absorbed > 0.f || HealthLost > 0.f; }
};

USTRUCT(BlueprintType)
struct SIMPLETD_API FTDVitals
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	float Health = 0.f;

	UPROPERTY(BlueprintReadOnly)
	float MaxHealth = 0.f;

	UPROPERTY(BlueprintReadOnly)
	float Shield = 0.f;

	UPROPERTY(BlueprintReadOnly)
	float Mana = 0.f;

	UPROPERTY(BlueprintReadOnly)
	float MaxMana = 0.f;
};

namespace TDCombat
{
	SIMPLETD_API FTDDamageResult ResolveDamage(const FTDHit& Hit, float Resistance, const FTDVitals& Target, float Reduction = 0.f);
}
