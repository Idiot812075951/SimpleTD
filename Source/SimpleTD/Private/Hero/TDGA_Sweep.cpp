#include "Hero/TDGA_Sweep.h"

#include "Combat/TDCombatComponent.h"
#include "Hero/TDGA_Bleed.h"
#include "Hero/TDHeroSkills.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(SweepAbility, "Ability.Darius.Decimate");

UTDGA_Sweep::UTDGA_Sweep()
{
	Slot = TEXT("Q");
	Id = SweepAbility;
	HitEvents.AddTag(TDHeroEvent::ApplyBleed);
	bArea = true;
	WindupCue = TDKit::CueQ;
}

void UTDGA_Sweep::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	const float Power = Ranked(BaseDamage) + Ranked(AttackDamageRatio) * Source.GetStat(ETDStat::AttackDamage);
	const FTDVitals Before = Source.GetVitals();
	float Healing = 0.f;
	for (UTDCombatComponent* Target : Targets)
	{
		if (Hit(Source, *Target, Power, ETDDamageType::Physical).Landed())
		{
			Healing = Target->GetRank() == ETDUnitRank::Boss ? MaxHealing : FMath::Min(Healing + HealingPerEnemy, MaxHealing);
		}
	}
	if (Source.Heal((Before.MaxHealth - Before.Health) * Healing) > 0.f)
	{
		Source.ExecuteGameplayCue(TDKit::CueHeal, FGameplayCueParameters());
	}
}
