#include "Examples/TDAbilityExamples.h"

#include "Combat/TDCombatComponent.h"
#include "Combat/TDEffects.h"
#include "GameFramework/Actor.h"

namespace TDExamples
{
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Burn, "Effect.Example.Burn");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Brand, "Effect.Example.Brand");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Siphon, "Ability.Example.Siphon");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Finisher, "Ability.Example.Finisher");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Inscription, "Ability.Example.Inscription");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Arc, "Ability.Example.Arc");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Pull, "Ability.Example.Pull");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Return, "Ability.Example.Return");
}

UTDGA_Siphon::UTDGA_Siphon()
{
	Slot = TEXT("Siphon");
	Id = TDExamples::Siphon;
	Range = 1000.f;
	ManaCost = { 10.f };
	CooldownSeconds = { .5f };
	bArea = true;
}

void UTDGA_Siphon::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	const float AP = Source.GetStat(ETDStat::AbilityPower);
	int32 Hits = 0;
	for (UTDCombatComponent* Target : Targets)
	{
		if (Hit(Source, *Target, 60.f + .5f * AP, ETDDamageType::Magic).Landed())
		{
			++Hits;
			Target->ApplyPeriodic(Source.MakeHit(6.f + .1f * AP, ETDDamageType::Magic, Id),
				UTDGE_Burn::StaticClass(), TDExamples::Burn);
		}
	}
	Source.Heal(4.f * FMath::Min(Hits, 6));
}

UTDGA_Finisher::UTDGA_Finisher()
{
	Slot = TEXT("Finisher");
	Id = TDExamples::Finisher;
	Range = 1000.f;
}

void UTDGA_Finisher::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	const int32 Stacks = Targets[0]->GetStacks(TDExamples::Burn, &Source);
	Hit(Source, *Targets[0], 25.f * (1 + Stacks), ETDDamageType::True);
}

UTDGA_Brand::UTDGA_Brand()
{
	Slot = TEXT("Brand");
	Id = TDExamples::Inscription;
	Range = 1000.f;
}

void UTDGA_Brand::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	Targets[0]->ApplyStatus(Source, UTDGE_Mark::StaticClass(), TDExamples::Brand, 4.f);
}

UTDGA_Arc::UTDGA_Arc()
{
	Slot = TEXT("Arc");
	Id = TDExamples::Arc;
	Range = 1000.f;
	bArea = true;
}

void UTDGA_Arc::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	const bool bSpread = Targets[0]->RemoveEffects(TDExamples::Brand, &Source) > 0;
	const float Base = 20.f + Source.GetStat(ETDStat::MaxMana) * .1f;
	for (UTDCombatComponent* Target : Targets)
	{
		if (Target == Targets[0] || bSpread)
		{
			Hit(Source, *Target, bSpread ? Base * 1.5f : Base, ETDDamageType::Magic);
		}
	}
}

UTDGA_Displacement::UTDGA_Displacement()
{
	Slot = TEXT("Displacement");
	Id = TDExamples::Pull;
	Range = 1000.f;
}

void UTDGA_Displacement::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	AActor* Body = Targets[0]->GetOwner();
	const FVector Offset = Source.GetOwner()->GetActorLocation() - Body->GetActorLocation();
	if (Targets[0]->Stagger(Source, .25f, true))
	{
		Body->AddActorWorldOffset(Offset.GetSafeNormal2D() * FMath::Min(120., Offset.Size2D()), true);
	}
}

UTDGA_Return::UTDGA_Return()
{
	Slot = TEXT("Return");
	Id = TDExamples::Return;
	Range = 1000.f;
}

void UTDGA_Return::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	AActor* Body = Targets[0]->GetOwner();
	const FVector Offset = Body->GetActorLocation() - Source.GetOwner()->GetActorLocation();
	Body->TeleportTo(Body->GetActorLocation() + Offset.GetSafeNormal2D() * 400., Body->GetActorRotation());
}
