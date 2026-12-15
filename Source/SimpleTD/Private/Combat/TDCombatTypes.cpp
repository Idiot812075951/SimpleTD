#include "Combat/TDCombatTypes.h"

namespace TDCombat
{
	UE_DEFINE_GAMEPLAY_TAG(Untargetable, "State.Untargetable");
	UE_DEFINE_GAMEPLAY_TAG(DebuffImmune, "Immunity.Debuff");
	UE_DEFINE_GAMEPLAY_TAG(SlowImmune, "Immunity.Slow");
	UE_DEFINE_GAMEPLAY_TAG(DisplacementImmune, "Immunity.Displacement");
	UE_DEFINE_GAMEPLAY_TAG(ControlImmune, "Immunity.Control");
	UE_DEFINE_GAMEPLAY_TAG(Slow, "Effect.Control.Slow");
	UE_DEFINE_GAMEPLAY_TAG(Reduction, "Effect.Defense.Reduction");
	UE_DEFINE_GAMEPLAY_TAG(Strength, "Data.Effect.Strength");
	UE_DEFINE_GAMEPLAY_TAG(Debuff, "Effect.Debuff");
	UE_DEFINE_GAMEPLAY_TAG(Windup, "State.Windup");
	UE_DEFINE_GAMEPLAY_TAG(BasicAttack, "Ability.Attack");
	UE_DEFINE_GAMEPLAY_TAG(BlockMovement, "State.Block.Movement");
	UE_DEFINE_GAMEPLAY_TAG(BlockAttacks, "State.Block.Attacks");
	UE_DEFINE_GAMEPLAY_TAG(BlockAbilities, "State.Block.Abilities");
	UE_DEFINE_GAMEPLAY_TAG(ImpactCue, "GameplayCue.Combat.Impact");
	UE_DEFINE_GAMEPLAY_TAG(Power, "Data.Damage.Power");
	UE_DEFINE_GAMEPLAY_TAG(Healing, "Data.Healing.Amount");
	UE_DEFINE_GAMEPLAY_TAG(DotImmune, "Immunity.Damage.Periodic");
	UE_DEFINE_GAMEPLAY_TAG(Casting, "State.Casting");
	UE_DEFINE_GAMEPLAY_TAG(Action, "Ability.Active");
	UE_DEFINE_GAMEPLAY_TAG(Airborne, "Effect.Control.Airborne");
	UE_DEFINE_GAMEPLAY_TAG(Stun, "Effect.Control.Stun");
	UE_DEFINE_GAMEPLAY_TAG(Knockdown, "Effect.Control.Stun.Knockdown");

	FTDDamageResult ResolveDamage(const FTDHit& Hit, float Resistance, const FTDVitals& Target, float ReductionRate)
	{
		FTDDamageResult Result;
		if (Target.Health <= 0.f || !FMath::IsFinite(Hit.Power) || Hit.Power <= 0.f)
		{
			return Result;
		}

		const float Resist = FMath::Max(0.f, Resistance);
		const float AfterPen = Resist * (1.f - FMath::Clamp(Hit.PenPercent, 0.f, 1.f)) - FMath::Max(0.f, Hit.PenFlat);
		const float Damage = Hit.Type == ETDDamageType::True
			? Hit.Power : Hit.Power * (100.f / (100.f + FMath::Max(0.f, AfterPen))) * (1.f - FMath::Clamp(ReductionRate, 0.f, 1.f));
		Result.Absorbed = FMath::Min(Target.Shield, Damage);
		Result.HealthLost = FMath::Min(Target.Health, Damage - Result.Absorbed);
		Result.bKilled = Result.HealthLost >= Target.Health;
		return Result;
	}
}
