#if WITH_DEV_AUTOMATION_TESTS

#include "TDDefenseFixture.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Hero/TDSinevaAnimInstance.h"
#include "Combat/TDEffects.h"
#include "Engine/Texture2D.h"
#include "Hero/TDGA_Sweep.h"
#include "Hero/TDHeroSkills.h"
#include "Hero/TDMasterYiAbilities.h"
#include "Hero/TDSinevaAbilities.h"

using TDTests::FDefenseFixture;
using TDTests::DefenseFlags;

namespace
{
	UTDCombatComponent* Dummy(FDefenseFixture& Test, float Distance, ETDUnitRank Rank = ETDUnitRank::Normal)
	{
		auto* Unit = Test.Spawn(Distance)->GetCombat();
		Unit->InitializeCombat({{ETDStat::MaxHealth, 5000.f}}, Rank);
		return Unit;
	}

	void SetRank(UTDCombatComponent& Hero, FName Slot, int32 Rank)
	{
		UClass* Class = Hero.FindSlot(Slot)->GetClass();
		Hero.ClearAbility(Hero.FindAbilitySpecFromClass(Class)->Handle);
		Hero.Grant(Class, false, Rank);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDDariusScaling, "SimpleTD.Combat.Darius.BlueprintScaling", DefenseFlags)
bool FTDDariusScaling::RunTest(const FString& Parameters)
{
	FDefenseFixture Test;
	auto& Hero = *Test.Hero;
	auto* Boss = Dummy(Test, 200, ETDUnitRank::Boss);
	Dummy(Test, 210);
	SetRank(Hero, "Q", 5);
	SetRank(Hero, "E", 5);
	TestEqual(TEXT("Penetration replaced on regrant"), Hero.GetStat(ETDStat::ArmorPenPercent), .4f, .001f);
	Hero.ApplyHit(Boss->MakeHit(500.f, ETDDamageType::True, {}));
	Hero.IncreaseBaseStat(ETDStat::AttackDamage, 20.f);
	TestTrue(TEXT("Cast rank 5 Q"), Hero.TryStart("Q"));
	Test.Advance(1.4);
	TestEqual(TEXT("Boss reaches healing cap"), Hero.GetVitals().Health, 755.f);
	TestEqual(TEXT("Q scales with total AD"), Boss->GetVitals().Health, 4690.f);
	TestEqual(TEXT("Level 5 cooldown"), Hero.Cooldown("Q"), 2.6f, .01f);
	TestTrue(TEXT("R on boss"), Hero.TryStart("R", Boss));
	Test.Advance(.86);
	TestEqual(TEXT("R uses 1 prior stack and 20 bonus AD"), Boss->GetVitals().Health, 4522.f, .01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDDariusRefund, "SimpleTD.Combat.Darius.CripplingStrikeRefund", DefenseFlags)
bool FTDDariusRefund::RunTest(const FString& Parameters)
{
	FDefenseFixture Test;
	auto& Hero = *Test.Hero;
	auto* Enemy = Dummy(Test, 170);
	Enemy->InitializeCombat({{ETDStat::MaxHealth, 110.f}});
	TestTrue(TEXT("W"), Hero.TryStart("W"));
	TestEqual(TEXT("Cost"), Hero.GetVitals().Mana, 220.f);
	TestTrue(TEXT("Attack"), Hero.TryStart("Attack"));
	Test.Advance(.61);
	TestFalse(TEXT("Empowered attack kills"), Enemy->IsAlive());
	TestEqual(TEXT("Full mana refund"), Hero.GetVitals().Mana, 250.f);
	TestEqual(TEXT("Half remaining cooldown"), Hero.Cooldown("W"), (5.f - .61f) * .5f, .01f);
	Hero.ReduceCooldown("W", 1.f);
	Enemy->InitializeCombat({{ETDStat::MaxHealth, 120.f}});
	Hero.OnDirectHit.AddLambda([&](UTDCombatComponent& Victim, const FTDHit& Hit, const FTDDamageResult&)
	{
		Victim.ApplyHit(Hero.MakeHit(15.f, ETDDamageType::True, Hit.Ability, ETDHitKind::Secondary));
	});
	Test.Advance(.4);
	Hero.TryStart("W");
	Hero.TryStart("Attack", Enemy);
	Test.Advance(.62);
	TestFalse(TEXT("Proc killed the victim"), Enemy->IsAlive());
	TestEqual(TEXT("Proc kill cannot refund W"), Hero.GetVitals().Mana, 220.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDYiAttack, "SimpleTD.Combat.MasterYi.AlphaAndDoubleStrike", DefenseFlags)
bool FTDYiAttack::RunTest(const FString& Parameters)
{
	FDefenseFixture Test("MasterYi");
	auto& Hero = *Test.Hero;
	auto* Enemy = Dummy(Test, 170);
	TestTrue(TEXT("E"), Hero.TryStart("E"));
	TestTrue(TEXT("Q"), Hero.TryStart("Q"));
	TestFalse(TEXT("Untargetable"), Hero.IsTargetable());
	Hero.ApplyHit(Enemy->MakeHit(400.f, ETDDamageType::Magic, {}));
	TestEqual(TEXT("Direct hit missed"), Hero.GetVitals().Health, 1000.f);
	Test.Advance(1.51);
	TestTrue(TEXT("Q finished"), Hero.IsTargetable() && !Hero.IsBusy());
	TestEqual(TEXT("Q repeats including reduced E"), Enemy->GetVitals().Health, 5000.f - (68.f + 15.f) * 1.75f, .01f);
	TestEqual(TEXT("Q does not refund itself"), Hero.Cooldown("Q"), 18.49f, .01f);
	const float Before = Enemy->GetVitals().Health;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		TestTrue(TEXT("Basic attack"), Hero.TryStart("Attack", Enemy));
		Test.Advance(.94);
	}
	TestEqual(TEXT("Four attacks, one extra strike and five on-hit effects"), Enemy->GetVitals().Health, Before - 460.f, .01f);
	TestEqual(TEXT("Five refunds"), Hero.Cooldown("Q"), 18.49f - 3.76f - 5.f, .01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDYiDeath, "SimpleTD.Combat.MasterYi.UntargetableDeath", DefenseFlags)
bool FTDYiDeath::RunTest(const FString& Parameters)
{
	FDefenseFixture Test("MasterYi");
	auto& Hero = *Test.Hero;
	auto* A = Dummy(Test, 170);
	auto* B = Dummy(Test, 180);
	auto* C = Dummy(Test, 190);
	Hero.ApplyPeriodic(A->MakeHit(1200.f, ETDDamageType::True, {}), UTDGE_Burn::StaticClass(), TDStatus::Bleed);
	TestTrue(TEXT("Alpha Strike"), Hero.TryStart("Q", A));
	Test.Advance(.8);
	TestEqual(TEXT("First target hit once"), A->GetVitals().Health, 4932.f);
	TestEqual(TEXT("Second target preferred"), B->GetVitals().Health, 4932.f);
	Test.Advance(.21);
	TestFalse(TEXT("Existing DoT kills during Q"), Hero.IsAlive());
	Test.Advance(1.);
	TestEqual(TEXT("Remaining strikes cancelled"), C->GetVitals().Health, 5000.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDYiGuard, "SimpleTD.Combat.MasterYi.ChannelAndTakedown", DefenseFlags)
bool FTDYiGuard::RunTest(const FString& Parameters)
{
	FDefenseFixture Test("MasterYi");
	auto& Hero = *Test.Hero;
	auto* Boss = Dummy(Test, 170, ETDUnitRank::Boss);
	auto* Other = Dummy(Test, 190);
	Hero.TryStart("E");
	Hero.TryStart("R");
	TestEqual(TEXT("R attack speed"), Hero.GetStat(ETDStat::AttackSpeed), .65f, .001f);
	TestTrue(TEXT("Meditate"), Hero.TryStart("W"));
	TestEqual(TEXT("Armor then initial guard"), Hero.ApplyHit(Boss->MakeHit(125.f, ETDDamageType::Physical, {})).HealthLost, 30.f, .01f);
	TestEqual(TEXT("True damage bypass"), Hero.ApplyHit(Boss->MakeHit(100.f, ETDDamageType::True, {})).HealthLost, 100.f);
	Test.Advance(1.1);
	TestTrue(TEXT("Periodic healing"), Hero.GetVitals().Health > 900.f);
	TestTrue(TEXT("Cancel by pressing W"), Hero.TryStart("W"));
	TestFalse(TEXT("Channel ended"), Hero.IsBusy());
	TestEqual(TEXT("Lingering guard"), Hero.ApplyHit(Boss->MakeHit(125.f, ETDDamageType::Physical, {})).HealthLost, 55.f, .01f);
	Test.Advance(.51);
	TestEqual(TEXT("Guard expires"), Hero.DamageReduction(), 0.f);
	TestEqual(TEXT("R paused during partial channel"), Hero.Clock(TDCombat::SlowImmune).Key, 6.49f, .02f);
	Boss->ApplyHit(Hero.MakeHit(5.f, ETDDamageType::True, {}));
	const float Remaining = Hero.Cooldown("E");
	Boss->ApplyHit(Other->MakeHit(6000.f, ETDDamageType::True, {}));
	TestEqual(TEXT("Assist reduces E"), Hero.Cooldown("E"), .3f * Remaining, .01f);
	TestEqual(TEXT("Assist extends R"), Hero.Clock(TDCombat::SlowImmune).Key, 13.49f, .02f);
	Other->ApplyHit(Hero.MakeHit(6000.f, ETDDamageType::True, {}));
	TestEqual(TEXT("Normal kill gives no additional refund"), Hero.Cooldown("E"), .3f * Remaining, .01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDSinevaGrenade, "SimpleTD.Combat.Sineva.Grenade", DefenseFlags)
bool FTDSinevaGrenade::RunTest(const FString& Parameters)
{
	FDefenseFixture Test("Sineva");
	auto& Hero = *Test.Hero;
	auto* Center = Dummy(Test, 490);
	auto* Rim = Dummy(Test, 680);
	auto* Far = Dummy(Test, 695);
	TestFalse(TEXT("Beyond range"), Hero.TryStart("Q", Rim));
	TestTrue(TEXT("Grenade"), Hero.TryStart("Q", Center));
	Test.Advance(.2);
	TestEqual(TEXT("No damage in flight"), Center->GetVitals().Health, 5000.f);
	Test.Advance(.26);
	TestEqual(TEXT("Center hit"), Center->GetVitals().Health, 4812.f);
	TestEqual(TEXT("AoE extends beyond cast range"), Rim->GetVitals().Health, 4812.f);
	TestEqual(TEXT("Outside radius"), Far->GetVitals().Health, 5000.f);
	Hero.ReduceCooldown("Q", 1.f);
	Hero.TryStart("Q", Center);
	Test.Advance(.46);
	Test.Advance(3.1);
	TestEqual(TEXT("Only one 3-tick bleed"), Center->GetVitals().Health, 4600.f, .01f);
	TestEqual(TEXT("Independent of Darius"), Center->GetStacks(TDStatus::Bleed), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDSinevaGrapple, "SimpleTD.Combat.Sineva.GrappleBash", DefenseFlags)
bool FTDSinevaGrapple::RunTest(const FString& Parameters)
{
	FDefenseFixture Test("Sineva");
	auto& Hero = *Test.Hero;
	auto* Far = Dummy(Test, 500);
	auto* Mid = Dummy(Test, 350);
	auto* Immune = Dummy(Test, 190);
	auto* Extra = Dummy(Test, 480, ETDUnitRank::Boss);
	auto* Behind = Dummy(Test, -180, ETDUnitRank::Elite);
	Immune->AddLooseGameplayTag(TDCombat::DisplacementImmune);
	int32 Hits = 0;
	int32 Attacks = 0;
	Hero.OnAttackLanded.AddLambda([&](UTDCombatComponent&, bool) { ++Attacks; });
	Hero.OnHitEffects.AddLambda([&](UTDCombatComponent&, float) { ++Hits; });
	TestTrue(TEXT("Grapple"), Hero.TryStart("W", Far));
	Test.Advance(.25);
	for (auto* Unit : {Far, Mid, Extra, Behind})
	{
		Unit->TickComponent(.25f, LEVELTICK_All, &Unit->PrimaryComponentTick);
		TestTrue(TEXT("Moving"), Unit->HasStatus(TDCombat::Airborne));
	}
	Test.Advance(.26);
	for (auto* Unit : {Far, Mid, Extra, Behind})
	{
		Unit->TickComponent(.26f, LEVELTICK_All, &Unit->PrimaryComponentTick);
		TestEqual(TEXT("Common arrival"), Unit->GetOwner()->GetActorLocation().X, Unit == Behind ? -145. : 145.);
	}
	Test.Advance(.02);
	TestEqual(TEXT("One attack for all targets"), Attacks, 1);
	TestEqual(TEXT("Includes in-range displacement immune"), Hits, 5);
	TestEqual(TEXT("Immune stayed"), Immune->GetOwner()->GetActorLocation().X, 190.);
	TestTrue(TEXT("Still knocked down"), Immune->HasStatus(TDCombat::Stun));
	TestEqual(TEXT("No E cooldown"), Hero.Cooldown("E"), 0.f);
	TestTrue(TEXT("Boss beyond the old count limit is knocked down"), Extra->HasStatus(TDCombat::Knockdown));
	TestTrue(TEXT("Rear elite knocked down and hit"), Behind->HasStatus(TDCombat::Knockdown) && Behind->GetVitals().Health < 5000.f);
	Far->AddLooseGameplayTag(TDCombat::ControlImmune);
	TestTrue(TEXT("Standalone E"), Hero.TryStart("E", Mid));
	Test.Advance(.02);
	TestEqual(TEXT("One additional attack"), Attacks, 2);
	TestEqual(TEXT("Control immune excluded from second attack"), Hits, 9);
	TestTrue(TEXT("E committed"), Hero.Cooldown("E") > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDManualCast, "SimpleTD.Combat.Defense.ManualCast", DefenseFlags)
bool FTDManualCast::RunTest(const FString& Parameters)
{
	FDefenseFixture Test("Sineva");
	auto& Hero = *Test.Hero;
	Hero.RequestManual("E");
	TestTrue(TEXT("No target explains failed input"), Test.Tower->FeedbackFor("E") == ETDInputResult::NoTarget);
	TestEqual(TEXT("No cooldown without a target"), Hero.Cooldown("E"), 0.f);
	auto* Enemy = Dummy(Test, 180);
	Hero.RequestManual("W");
	Hero.RequestManual("R");
	Hero.RequestManual("Q");
	TestTrue(TEXT("Latest key queued"), Test.Tower->FeedbackFor("Q") == ETDInputResult::Queued);
	Hero.SetAutomatic("Attack", true);
	Test.Advance(.25);
	TestEqual(TEXT("No early Q"), Hero.Cooldown("Q"), 0.f);
	Test.Advance(.26);
	TestTrue(TEXT("Manual Q wins over auto attack"), Hero.Cooldown("Q") > 0.f && Hero.Cooldown("Attack") == 0.f);
	TestEqual(TEXT("Earlier input replaced"), Hero.Cooldown("R"), 0.f);
	Hero.RequestManual("Q");
	TestTrue(TEXT("Cooldown reported"), Test.Tower->FeedbackFor("Q") == ETDInputResult::Cooldown);
	Hero.SetAutomatic("Attack", false);
	Test.Advance(.55);
	TestTrue(TEXT("Grapple bash also resolved"), Enemy->HasStatus(TDCombat::Knockdown));
	Hero.Stagger(*Enemy, 1.f, false);
	Hero.RequestManual("R");
	TestTrue(TEXT("Control blocks manual activation"), Test.Tower->FeedbackFor("R") == ETDInputResult::Blocked);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDSinevaGuard, "SimpleTD.Combat.Sineva.ShieldAndCounter", DefenseFlags)
bool FTDSinevaGuard::RunTest(const FString& Parameters)
{
	FDefenseFixture Test("Sineva");
	auto& Hero = *Test.Hero;
	auto* Front = Dummy(Test, 170);
	auto* Rear = Dummy(Test, -170);
	auto* Guard = CastChecked<UTDGA_ShieldGuard>(Hero.FindGranted(UTDGA_ShieldGuard::StaticClass())->GetPrimaryInstance());
	auto* Suit = CastChecked<UTDGA_RiotSuit>(Hero.FindGranted(UTDGA_RiotSuit::StaticClass())->Ability);
	TGuardValue<float> RearAlways(Guard->BlockChance, 1.f);
	TGuardValue<float> FrontAlways(Suit->BlockChance[0], 1.f);
	TGuardValue<float> CounterAlways(Suit->CounterChance, 1.f);
	int32 Effects = 0;
	Rear->OnHitEffects.AddLambda([&](UTDCombatComponent&, float) { ++Effects; });
	TestFalse(TEXT("Rear attack blocked"), Rear->Strike(Hero, TDCombat::BasicAttack, 100.f).Landed());
	TestEqual(TEXT("Blocked on-hit"), Effects, 0);
	TestTrue(TEXT("Front attack lands"), Front->Strike(Hero, TDCombat::BasicAttack, 100.f).Landed());
	Hero.ApplyPeriodic(Rear->MakeHit(10.f, ETDDamageType::True, {}), UTDGE_Burn::StaticClass(), TDStatus::Bleed);
	TestTrue(TEXT("Suit"), Hero.TryStart("R"));
	TestEqual(TEXT("Armor multiplier"), Hero.GetStat(ETDStat::Armor), 27.5f, .01f);
	TestFalse(TEXT("New CC blocked"), Hero.Stagger(*Front, 2.f, false));
	Hero.ApplyPeriodic(Front->MakeHit(30.f, ETDDamageType::True, {}), UTDGE_Burn::StaticClass(), TDStatus::Bleed);
	TestEqual(TEXT("Only existing DoT left"), Hero.GetStacks(TDStatus::Bleed), 1);
	TestTrue(TEXT("Rear now exposed"), Rear->Strike(Hero, TDCombat::BasicAttack, 100.f).Landed());
	TestTrue(TEXT("E requested"), Hero.TryStart("E", Front));
	TestFalse(TEXT("Front blocked"), Front->Strike(Hero, TDCombat::BasicAttack, 100.f).Landed());
	Test.Advance(.02);
	TestEqual(TEXT("One counter wins over E"), Front->GetVitals().Health, 4920.f);
	auto* Anim = Cast<UTDSinevaAnimInstance>(Test.Tower->FindComponentByClass<USkeletalMeshComponent>()->GetAnimInstance());
	if (!TestNotNull(TEXT("Guard anim instance"), Anim))
	{
		return false;
	}
	Test.Advance(.3);
	TestEqual(TEXT("Counter chain"), GetNameSafe(Anim->DisplaySequence.Get()), FString(TEXT("A_Sineva_X_Block_Bash_Attack")));
	TestEqual(TEXT("Standalone cost avoided"), Hero.Cooldown("E"), 0.f);
	Test.Advance(1.8);
	TestTrue(TEXT("Original attacker still getting up"), Front->HasStatus(TDCombat::BlockAttacks));
	auto* Reinforcement = Dummy(Test, 175);
	TestFalse(TEXT("Block during counter lock"), Reinforcement->Strike(Hero, TDCombat::BasicAttack, 100.f).Landed());
	Test.Advance(.02);
	TestEqual(TEXT("Counter has independent cooldown"), Front->GetVitals().Health, 4920.f);
	TestEqual(TEXT("Fresh attacker not countered"), Reinforcement->GetVitals().Health, 5000.f);
	TestEqual(TEXT("No follow-up while locked"), GetNameSafe(Anim->DisplaySequence.Get()), FString(TEXT("A_Sineva_X_Block")));
	TestTrue(TEXT("Regular attacks still allowed"), Hero.TryStart("Attack", Front));
	Test.Advance(1.2);
	TestEqual(TEXT("Regular attack hits"), Front->GetVitals().Health, 4840.f);
	Test.Advance(9.);
	TestEqual(TEXT("Armor restored"), Hero.GetStat(ETDStat::Armor), 25.f);
	TestFalse(TEXT("Rear block restored"), Rear->Strike(Hero, TDCombat::BasicAttack, 100.f).Landed());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDSinevaArt, "SimpleTD.Combat.Sineva.Figure", DefenseFlags)
bool FTDSinevaArt::RunTest(const FString& Parameters)
{
	FDefenseFixture Test("Sineva");
	auto& Hero = *Test.Hero;
	auto* Target = Dummy(Test, 170);
	auto* Mesh = Test.Tower->FindComponentByClass<USkeletalMeshComponent>();
	auto* Anim = Cast<UTDSinevaAnimInstance>(Mesh->GetAnimInstance());
	if (!TestNotNull(TEXT("Game tower uses Sineva graph"), Anim))
	{
		return false;
	}
	auto Step = [&Test](int32 Frames)
	{
		for (int32 Index = 0; Index < Frames; ++Index)
		{
			Test.Advance(1. / 24.);
		}
	};
	auto Pose = [this, Anim](const TCHAR* Name)
	{
		TestEqual(Name, GetNameSafe(Anim->DisplaySequence.Get()), FString(TEXT("A_Sineva_")) + Name);
	};
	TestEqual(TEXT("All motion clips"), Anim->Motions.Num(), 18);
	TestTrue(TEXT("Normal attack"), Hero.TryStart("Attack", Target));
	TestEqual(TEXT("Normal montage"), GetNameSafe(Anim->GetCurrentActiveMontage()), FString(TEXT("AM_Sineva_Attack")));
	Step(32);
	TestTrue(TEXT("R"), Hero.TryStart("R"));
	Step(3);
	Pose(TEXT("X_On"));
	Step(14);
	Pose(TEXT("X_Hold"));
	TestTrue(TEXT("Shield deployed"), Anim->GetCurveValue(TEXT("SN_Deployment")) > .95f);
	TestTrue(TEXT("Shield attack"), Hero.TryStart("Attack", Target));
	TestEqual(TEXT("Shield montage"), GetNameSafe(Anim->GetCurrentActiveMontage()), FString(TEXT("AM_Sineva_X_Attack")));
	Step(8);
	TestEqual(TEXT("Attack takes priority"), Anim->DisplayWeight, 0.f);
	TestTrue(TEXT("Shield stays deployed in montage"), Anim->GetCurveValue(TEXT("SN_Deployment")) > .95f);
	TestEqual(TEXT("No premature hit"), Target->GetVitals().Health, 4920.f);
	Step(26);
	TestEqual(TEXT("Exactly one shield attack"), Target->GetVitals().Health, 4840.f);
	Pose(TEXT("X_Hold"));
	TestTrue(TEXT("Q"), Hero.TryStart("Q", Target));
	Step(3);
	Pose(TEXT("X_G"));
	Step(24);
	Pose(TEXT("X_Hold"));
	TestTrue(TEXT("W"), Hero.TryStart("W", Target));
	Step(3);
	Pose(TEXT("X_V"));
	Step(12);
	Pose(TEXT("X_V_Bash_Attack"));
	Step(30);
	Pose(TEXT("X_Hold"));
	TestTrue(TEXT("E"), Hero.TryStart("E", Target));
	Step(3);
	Pose(TEXT("X_Bash_Attack"));
	Step(28);
	Pose(TEXT("X_Hold"));
	Step(150);
	Pose(TEXT("Idle"));
	TestTrue(TEXT("Shield packed"), Anim->GetCurveValue(TEXT("SN_Deployment")) < .05f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDSinevaTransition, "SimpleTD.Combat.Sineva.Transitions", DefenseFlags)
bool FTDSinevaTransition::RunTest(const FString& Parameters)
{
	FDefenseFixture Test("Sineva");
	auto& Hero = *Test.Hero;
	auto* Target = Dummy(Test, 170);
	auto* Mesh = Test.Tower->FindComponentByClass<USkeletalMeshComponent>();
	auto* Anim = Cast<UTDSinevaAnimInstance>(Mesh->GetAnimInstance());
	if (!TestNotNull(TEXT("Sineva graph"), Anim))
	{
		return false;
	}
	TArray<FName> Played;
	auto Record = [&Test, &Played, Anim](int32 Frames)
	{
		for (int32 Index = 0; Index < Frames; ++Index)
		{
			Test.Advance(1. / 24.);
			const FName Clip = Anim->DisplaySequence ? Anim->DisplaySequence->GetFName() : NAME_None;
			if (Played.IsEmpty() || Played.Last() != Clip)
			{
				Played.Add(Clip);
			}
		}
	};
	TestTrue(TEXT("Standalone E outside R"), Hero.TryStart("E", Target));
	Record(54);
	TestTrue(TEXT("Deploy, bash, put away, rest"), Played == TArray<FName>{
		TEXT("A_Sineva_X_On"), TEXT("A_Sineva_X_Bash_Attack"), TEXT("A_Sineva_X_Off"), TEXT("A_Sineva_Idle") });
	Played.Reset();
	TestTrue(TEXT("Suit"), Hero.TryStart("R"));
	TestTrue(TEXT("Q in deployment"), Hero.TryStart("Q", Target));
	Record(1);
	Hero.RequestManual("W");
	TestTrue(TEXT("W buffered during Q flight"), Test.Tower->FeedbackFor("W") == ETDInputResult::Queued);
	Record(77);
	TestTrue(TEXT("W activated after Q"), Hero.Cooldown("W") > 0.f);
	TestTrue(FString(TEXT("Burst retains Q and extends W exactly once: ")) + FString::JoinBy(Played, TEXT(" "), [](FName Clip) { return Clip.ToString(); }), Played == TArray<FName>{
		TEXT("A_Sineva_X_On"), TEXT("A_Sineva_X_G"), TEXT("A_Sineva_X_V"), TEXT("A_Sineva_X_V_Bash_Attack"), TEXT("A_Sineva_X_Hold") });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDHeroGuideTest, "SimpleTD.Combat.HUD.HeroGuide", DefenseFlags)
bool FTDHeroGuideTest::RunTest(const FString& Parameters)
{
	for (const FName Id : {FName("Darius"), FName("MasterYi"), FName("Sineva")})
	{
		FDefenseFixture Test(Id);
		const auto& Tower = *Test.Tower;
		TestFalse(TEXT("Localized hero name saved"), Tower.GetHeroName().IsEmpty());
		TestNotNull(TEXT("Portrait saved"), Tower.GetPortrait(false));
		const auto& Icons = Tower.GetSkillIcons();
		if (Id == TEXT("Darius"))
		{
			TestEqual(TEXT("Bloodrage keeps the hero portrait"), Tower.GetPortrait(true), Tower.GetPortrait(false));
			TestTrue(TEXT("Hemorrhage artwork occupies the passive slot"), Icons.IsValidIndex(0)
				&& Icons[0] && Icons[0]->GetFName() == TEXT("T_Darius_Hemorrhage"));
		}
		TestEqual(TEXT("Five skill sprites"), Icons.Num(), 5);
		TSet<const UTexture2D*> Unique;
		for (const auto& Icon : Icons)
		{
			TestNotNull(TEXT("Loaded UI texture"), Icon.Get());
			Unique.Add(Icon.Get());
		}
		TestEqual(TEXT("Distinct sprites"), Unique.Num(), 5);
		int32 Entries = 0;
		for (const FTDGrantedSkill& Grant : Tower.GetLoadout())
		{
			const auto* Active = Cast<UTDAbility>(Grant.Ability.GetDefaultObject());
			if (Active && Active->Slot == TEXT("Attack"))
			{
				continue;
			}
			++Entries;
			TestFalse(TEXT("Skill has a name"), Grant.DisplayName.IsEmpty());
			TestFalse(TEXT("Skill has a description"), Grant.Description.IsEmpty());
		}
		TestEqual(TEXT("One passive and four active entries"), Entries, 5);
	}
	return true;
}

#endif
