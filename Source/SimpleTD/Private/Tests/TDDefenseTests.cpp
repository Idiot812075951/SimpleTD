#include "Defense/TDDefenseTower.h"
#include "Defense/TDDefenseMode.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/TDCombatComponent.h"
#include "Combat/TDEffects.h"
#include "Defense/TDCubeEnemy.h"
#include "Defense/TDMonsterMesh.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/World.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Combat/TDAnimNotify_AbilityEvent.h"
#include "Engine/Engine.h"
#include "TimerManager.h"
#include "Hero/TDHeroSkills.h"
#include "Hero/TDSinevaAbilities.h"
#include "Hero/TDGA_Sweep.h"
#include "Hero/TDGA_Bleed.h"
#include "Misc/AutomationTest.h"

#include "TDDefenseFixture.h"

using TDTests::FDefenseFixture;
using TDTests::DefenseFlags;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDMonsterPresentation, "SimpleTD.Combat.Defense.StarDevourers", DefenseFlags)
bool FTDMonsterPresentation::RunTest(const FString& Parameters)
{
	FDefenseFixture Test;
	struct FCase
	{
		const TCHAR* Name;
		ETDUnitRank Rank;
		bool bRunner;
	};
	const FCase Cases[] = {
		{TEXT("Imp"), ETDUnitRank::Normal, false}, {TEXT("Runner"), ETDUnitRank::Normal, true},
		{TEXT("Crystal"), ETDUnitRank::Elite, false}, {TEXT("King"), ETDUnitRank::Boss, false}
	};
	for (const FCase& Model : Cases)
	{
		ATDCubeEnemy* Enemy = Test.World->SpawnActor<ATDCubeEnemy>(FVector(410, 0, 34), FRotator::ZeroRotator);
		Enemy->DispatchBeginPlay();
		Enemy->StartApproach(*Test.Tower, 1, Model.Rank, Model.bRunner);
		UTDMonsterMesh::Install(*Enemy);
		UTDMonsterMesh* Mesh = Enemy->FindComponentByClass<UTDMonsterMesh>();
		if (!TestNotNull(TEXT("Attached monster mesh"), Mesh))
		{
			return false;
		}
		auto CheckMotion = [this, Mesh](const TCHAR* Action)
		{
			Mesh->TickComponent(.016f, LEVELTICK_All, nullptr);
			UAnimSingleNodeInstance* Anim = Mesh->GetSingleNodeInstance();
			UAnimationAsset* Clip = Anim ? Anim->GetAnimationAsset() : nullptr;
			TestTrue(Action, Clip && Clip->GetName().EndsWith(Action) && Mesh->GetSkeletalMeshAsset() &&
				Clip->GetSkeleton() == Mesh->GetSkeletalMeshAsset()->GetSkeleton());
		};
		CheckMotion(TEXT("_Move"));
		TestEqual(TEXT("Spawned model"), GetNameSafe(Mesh->GetSkeletalMeshAsset()), FString(TEXT("SK_Star_")) + Model.Name);
		TestTrue(TEXT("Feet aligned"), FMath::IsNearlyZero(Mesh->GetComponentLocation().Z, .01));
		Enemy->SetActorLocation(FVector(170, 0, Enemy->GetActorLocation().Z));
		Enemy->Tick(.01f);
		CheckMotion(TEXT("_Attack"));
		UTDCombatComponent* Unit = Enemy->GetCombat();
		Unit->Stagger(*Test.Hero, .5f, false);
		CheckMotion(TEXT("_Stun"));
		Unit->Stagger(*Test.Hero, .6f, true);
		CheckMotion(TEXT("_Airborne"));
		Test.Advance(.65);
		CheckMotion(TEXT("_Land"));
		Unit->ApplyHit(Test.Hero->MakeHit(5000.f, ETDDamageType::True, {}));
		CheckMotion(TEXT("_Death"));
		TestFalse(TEXT("Dead before animation finishes"), Unit->IsAlive());
		TestTrue(TEXT("Unhidden corpse plays out"), !Enemy->IsHidden() && Enemy->GetLifeSpan() > 1.f);
	}
	TestEqual(TEXT("One award per monster"), Test.Tower->GetKills(), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDDefenseControl, "SimpleTD.Combat.Defense.AirborneInterrupt", DefenseFlags)
bool FTDDefenseControl::RunTest(const FString& Parameters)
{
	FDefenseFixture Test;
	ATDCubeEnemy* Enemy = Test.Spawn(170.);
	UTDCombatComponent* Unit = Enemy->GetCombat();
	Unit->Grant(UTDGA_Prime::StaticClass());
	int32 Links = 0;
	Unit->OnCue.AddLambda([&](const FGameplayCueParameters& Cue)
	{
		Links += Cue.OriginalTag == TDKit::CueLink && Cue.Instigator.Get() == Test.Tower;
	});
	Enemy->Tick(.01f);
	TestTrue(TEXT("Melee starts windup"), Enemy->IsWindingUp());
	TestTrue(TEXT("Start knockup"), Test.Hero->TryStart(TEXT("E")));
	Test.Step(.44, *Enemy);
	TestFalse(TEXT("Interrupted before impact"), Enemy->IsWindingUp());
	TestEqual(TEXT("Airborne target receives its own cue"), Links, 1);
	TestTrue(TEXT("Attacks blocked"), Unit->HasStatus(TDCombat::BlockAttacks));
	TestTrue(TEXT("Spells blocked"), Unit->HasStatus(TDCombat::BlockAbilities));
	TestFalse(TEXT("Cannot cast"), Unit->TryStart(TEXT("W")));
	Test.Step(.43, *Enemy);
	TestTrue(TEXT("Airborne ignores 35 percent tenacity"), Unit->HasStatus(TDCombat::BlockMovement));
	TestTrue(TEXT("Raised above ground"), Enemy->GetActorLocation().Z > 34.);
	Test.Step(.58, *Enemy);
	TestEqual(TEXT("No horizontal movement"), Enemy->GetActorLocation().X, 170.);
	TestTrue(TEXT("Can cast after landing"), Unit->TryStart(TEXT("W")));
	TestEqual(TEXT("Landed"), Enemy->GetActorLocation().Z, 34.);
	TestTrue(TEXT("Fresh windup"), Enemy->IsWindingUp());
	Test.Step(.54, *Enemy);
	TestEqual(TEXT("No old delayed damage"), Test.Hero->GetVitals().Health, 1000.f);
	Test.Step(.05, *Enemy);
	TestTrue(TEXT("New attack hits"), Test.Hero->GetVitals().Health < 1000.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDDefenseEconomy, "SimpleTD.Combat.Defense.KillAndPurchase", DefenseFlags)
bool FTDDefenseEconomy::RunTest(const FString& Parameters)
{
	FDefenseFixture Test;
	ATDDefenseTower* Tower = Test.Tower;
	const int32 AD = static_cast<int32>(ETDStat::AttackDamage);
	Tower->Buy(AD);
	TestEqual(TEXT("Reject no funds"), Tower->Level(AD), 0);
	for (int32 I = 0; I < static_cast<int32>(ETDStat::Count); ++I)
	{
		TestEqual(TEXT("All tower stats configured except movement"), Tower->Rule(I) != nullptr,
			I != static_cast<int32>(ETDStat::MoveSpeed));
	}
	for (int32 I = 0; I < 6; ++I)
	{
		UTDCombatComponent* Unit = Test.Spawn(470.)->GetCombat();
		const FTDHit Hit = Test.Hero->MakeHit(5000.f, ETDDamageType::True, {}, I == 0 ? ETDHitKind::Periodic : ETDHitKind::Skill);
		Unit->ApplyHit(Hit);
		Unit->ApplyHit(Hit);
		TestEqual(TEXT("One award per death"), Tower->GetKills(), I + 1);
		Tower->Buy(AD);
	}
	TestEqual(TEXT("Upgrades capped"), Tower->Level(AD), 5);
	TestEqual(TEXT("AD +50"), Test.Hero->GetStat(ETDStat::AttackDamage), 130.f);
	TestEqual(TEXT("No overcharge"), Tower->GetGold(), 10);
	Tower->Buy(-1);
	Tower->Buy(255);
	Tower->Buy(static_cast<int32>(ETDStat::ArmorPenPercent));
	TestEqual(TEXT("Pen +10 points"), Test.Hero->GetStat(ETDStat::ArmorPenPercent), .30f, .001f);
	Test.Hero->ApplyHit(Test.Hero->MakeHit(5000.f, ETDDamageType::True, {}));
	Tower->CreditKill();
	TestEqual(TEXT("Stopped after death"), Tower->GetGold(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDDefenseSkills, "SimpleTD.Combat.Defense.CastAndBleed", DefenseFlags)
bool FTDDefenseSkills::RunTest(const FString& Parameters)
{
	FDefenseFixture Test;
	ATDCubeEnemy* Enemy = Test.Spawn(260.);
	UTDCombatComponent* Unit = Enemy->GetCombat();
	UTDCombatComponent* Far = Test.Spawn(505.)->GetCombat();
	UTDCombatComponent* Hero = Test.Hero;
	Hero->ApplyHit(Hero->MakeHit(150.f, ETDDamageType::True, {}));
	int32 MotionCount = 0;
	int32 Impacts = 0;
	Hero->OnCue.AddLambda([&](const FGameplayCueParameters& Cue)
	{
		MotionCount += Cue.OriginalTag == TDKit::CueQ;
	});
	Unit->OnCue.AddLambda([&](const FGameplayCueParameters& Cue)
	{
		Impacts += Cue.OriginalTag == TDCombat::ImpactCue && Cue.Instigator.Get() == Test.Tower;
	});
	TestTrue(TEXT("Q"), Test.Hero->TryStart(TEXT("Q")));
	TestFalse(TEXT("Cannot overlap another windup"), Test.Hero->TryStart(TEXT("E")));
	Test.Step(.95, *Enemy);
	TestEqual(TEXT("One heal"), Hero->GetVitals().Health, 875.5f);
	TestEqual(TEXT("One Q motion cue"), MotionCount, 1);
	TestEqual(TEXT("One impact cue on the affected unit from the caster"), Impacts, 1);
	TestEqual(TEXT("Out of range"), Far->GetVitals().Health, 253.f);
	const FGameplayTag Wound = TDStatus::Bleed;
	TestEqual(TEXT("Bleed from Q"), Unit->GetStacks(Wound, Hero), 1);
	Test.Step(.45, *Enemy);
	TestTrue(TEXT("Prime W"), Test.Hero->TryStart(TEXT("W")));
	TestTrue(TEXT("Follow up attack"), Test.Hero->TryStart(TEXT("Attack"), Unit));
	Test.Step(.61, *Enemy);
	TestEqual(TEXT("Second stack"), Unit->GetStacks(Wound, Hero), 2);
	TestEqual(TEXT("Slow"), Unit->GetStat(ETDStat::MoveSpeed), 10.3f, .01f);
	Unit->ApplyHit(Hero->MakeHit(Unit->GetVitals().Health - 1.f, ETDDamageType::True, {}));
	Test.Step(.95, *Enemy);
	TestEqual(TEXT("Bleed kill credited"), Test.Tower->GetGold(), 10);
	TestFalse(TEXT("Cannot finish a corpse"), Test.Hero->TryStart(TEXT("R"), Unit));
	ATDCubeEnemy* Second = Test.Spawn(260.);
	TestFalse(TEXT("Normal target rejected"), Test.Hero->TryStart("R", Second->GetCombat()));
	Second->GetCombat()->InitializeCombat({{ETDStat::MaxHealth, 253.f}, {ETDStat::Armor, 100.f}}, ETDUnitRank::Elite);
	TestTrue(TEXT("R"), Test.Hero->TryStart(TEXT("R")));
	Test.Step(.85, *Second);
	TestEqual(TEXT("R ignores armor"), Second->GetCombat()->GetVitals().Health, 128.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDDefenseTargetLock, "SimpleTD.Combat.Defense.TargetAndDeath", DefenseFlags)
bool FTDDefenseTargetLock::RunTest(const FString& Parameters)
{
	FDefenseFixture Test;
	ATDCubeEnemy* One = Test.Spawn(190.);
	One->GetCombat()->InitializeCombat({{ETDStat::MaxHealth, 250.f}}, ETDUnitRank::Elite);
	ATDCubeEnemy* Two = Test.Spawn(290.);
	TestTrue(TEXT("Commit R"), Test.Hero->TryStart(TEXT("R"), One->GetCombat()));
	One->GetCombat()->ApplyHit(Test.Hero->MakeHit(500.f, ETDDamageType::True, {}));
	Test.Step(.86, *Two);
	TestEqual(TEXT("No retarget on death"), Two->GetCombat()->GetVitals().Health, 253.f);
	Test.Step(.5, *Two);
	TestTrue(TEXT("Cast after recovery"), Test.Hero->TryStart(TEXT("Attack")));
	Test.Hero->Stagger(*Two->GetCombat(), .15f, true);
	Test.Step(.42, *Two);
	TestEqual(TEXT("Cancelled even after short interrupt expires"), Two->GetCombat()->GetVitals().Health, 253.f);
	Test.Hero->ApplyHit(Two->GetCombat()->MakeHit(5000.f, ETDDamageType::True, {}));
	TestFalse(TEXT("Death blocks new casts"), Test.Hero->TryStart(TEXT("Q")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDRankTest, "SimpleTD.Combat.Defense.RageEligibility", DefenseFlags)
bool FTDRankTest::RunTest(const FString& Parameters)
{
	const FGameplayTag Rage = TDStatus::BloodRage;
	const FGameplayTag Bleed = TDStatus::Bleed;
	for (const ETDUnitRank Rank : {ETDUnitRank::Normal, ETDUnitRank::Elite, ETDUnitRank::Boss})
	{
		FDefenseFixture Test;
		UTDCombatComponent* Unit = Test.Spawn(240.)->GetCombat();
		Unit->InitializeCombat({{ETDStat::MaxHealth, 10000.f}}, Rank);
		TestTrue(TEXT("First Q"), Test.Hero->TryStart(TEXT("Q")));
		Test.Advance(1.4);
		TestEqual(TEXT("Q without rage applies only one stack"), Unit->GetStacks(Bleed, Test.Hero), 1);
		for (int32 Stack = 2; Stack <= 5; ++Stack)
		{
			TestTrue(TEXT("Attack"), Test.Hero->TryStart(TEXT("Attack"), Unit));
			Test.Advance(.9);
			TestEqual(TEXT("Exactly one more stack"), Unit->GetStacks(Bleed, Test.Hero), Stack);
		}
		TestEqual(TEXT("Rage only on elite or boss"), Test.Hero->HasStatus(Rage), Rank != ETDUnitRank::Normal);
		TestEqual(TEXT("Rank one Q cooldown"), Test.Hero->Cooldown(TEXT("Q")), 4.f, .001f);
		UTDCombatComponent* Other = Test.Spawn(230.)->GetCombat();
		TestTrue(TEXT("Prime another target"), Test.Hero->TryStart(TEXT("Attack"), Other));
		Test.Advance(.9);
		TestEqual(TEXT("Rage spreads to normal targets"), Other->GetStacks(Bleed, Test.Hero), Rank == ETDUnitRank::Normal ? 1 : 5);
		Test.Advance(4.2);
		TestFalse(TEXT("Normals cannot refresh rage"), Test.Hero->HasStatus(Rage));
		TestEqual(TEXT("Temporary attack damage expired"), Test.Hero->GetStat(ETDStat::AttackDamage), 80.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDExecutionTest, "SimpleTD.Combat.Defense.ExecutionReset", DefenseFlags)
bool FTDExecutionTest::RunTest(const FString& Parameters)
{
	for (const ETDUnitRank Rank : {ETDUnitRank::Normal, ETDUnitRank::Elite, ETDUnitRank::Boss})
	{
		FDefenseFixture Test;
		UTDCombatComponent* Unit = Test.Spawn(240.)->GetCombat();
		Unit->InitializeCombat({{ETDStat::MaxHealth, 125.f}}, Rank);
		if (Rank == ETDUnitRank::Normal)
		{
			TestFalse(TEXT("No execution on minions"), Test.Hero->TryStart("R", Unit));
			TestEqual(TEXT("No CD wasted"), Test.Hero->Cooldown("R"), 0.f);
			continue;
		}
		TestTrue(TEXT("R"), Test.Hero->TryStart(TEXT("R"), Unit));
		TestEqual(TEXT("CD starts on windup"), Test.Hero->Cooldown(TEXT("R")), 120.f);
		Test.Advance(.85);
		TestFalse(TEXT("Target killed"), Unit->IsAlive());
		TestEqual(TEXT("Execute eligibility"), Test.Hero->HasStatus(TDStatus::BloodRage), Rank != ETDUnitRank::Normal);
		TestEqual(TEXT("R resets only for high ranks"), Test.Hero->Cooldown(TEXT("R")) == 0.f, Rank != ETDUnitRank::Normal);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDRateTest, "SimpleTD.Combat.Defense.HasteAndRange", DefenseFlags)
bool FTDRateTest::RunTest(const FString& Parameters)
{
	FDefenseFixture Test;
	UTDCombatComponent* Unit = Test.Spawn(325.)->GetCombat();
	TestFalse(TEXT("Out of range"), Test.Hero->TryStart(TEXT("Attack")));
	Test.Hero->IncreaseBaseStat(ETDStat::AttackRange, 30.f);
	Test.Hero->IncreaseBaseStat(ETDStat::AbilityHaste, 50.f);
	Test.Hero->IncreaseBaseStat(ETDStat::UltimateHaste, 50.f);
	Test.Hero->IncreaseBaseStat(ETDStat::AttackSpeed, .5f);
	Test.Hero->IncreaseBaseStat(ETDStat::CritChance, 1.f);
	Test.Hero->IncreaseBaseStat(ETDStat::LifeSteal, .1f);
	Test.Hero->ApplyHit(Test.Hero->MakeHit(200.f, ETDDamageType::True, {}));
	TestFalse(TEXT("Range upgrade does not enlarge Q"), Test.Hero->TryStart(TEXT("Q")));
	TestTrue(TEXT("Upgrade allows attack"), Test.Hero->TryStart(TEXT("Attack")));
	TestEqual(TEXT("Attack speed only"), Test.Hero->Cooldown(TEXT("Attack")), .85f / 1.5f, .001f);
	Test.Advance(.28);
	TestEqual(TEXT("Guaranteed 200% crit"), Unit->GetVitals().Health, 253.f - 160.f / 1.144f, .01f);
	TestEqual(TEXT("Healing from actual damage"), Test.Hero->GetVitals().Health, 800.f + 16.f / 1.144f, .01f);
	Test.Advance(.4);
	Test.Spawn(250.)->GetCombat()->InitializeCombat({{ETDStat::MaxHealth, 5000.f}}, ETDUnitRank::Boss);
	TestTrue(TEXT("Q cast"), Test.Hero->TryStart(TEXT("Q")));
	TestEqual(TEXT("Ability haste"), Test.Hero->Cooldown(TEXT("Q")), 9.f / 1.5f, .001f);
	Test.Advance(1.55);
	TestFalse(TEXT("Rejected after recovery until CD ends"), Test.Hero->TryStart(TEXT("Q")));
	TestTrue(TEXT("Other abilities available"), Test.Hero->TryStart(TEXT("R")));
	TestEqual(TEXT("R receives both haste stats"), Test.Hero->Cooldown(TEXT("R")), 60.f, .001f);
	Test.Advance(4.55);
	TestTrue(TEXT("Q ready after cooldown"), Test.Hero->TryStart(TEXT("Q")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDAutomaticTest, "SimpleTD.Combat.Defense.IndependentAutomation", DefenseFlags)
bool FTDAutomaticTest::RunTest(const FString& Parameters)
{
	FDefenseFixture Test;
	auto* Unit = Test.Spawn(200.)->GetCombat();
	Unit->InitializeCombat({{ETDStat::MaxHealth, 10000.f}});
	Test.Tower->ToggleAutomatic("Passive");
	Test.Tower->ToggleAutomatic("Unknown");
	TestFalse(TEXT("No passive switch"), Test.Hero->IsAutomatic("Passive"));
	TestFalse(TEXT("No unknown switch"), Test.Hero->IsAutomatic("Unknown"));
	Test.Tower->ToggleAutomatic("Q");
	Test.Advance(.02);
	TestTrue(TEXT("Only Q started"), Test.Hero->Cooldown("Q") > 0.f && Test.Hero->Cooldown("Attack") == 0.f);
	Test.Tower->ToggleAutomatic("Q");
	Test.Advance(1.45);
	TestEqual(TEXT("Already committed Q still hits"), Unit->GetVitals().Health, 9870.f);
	TestTrue(TEXT("Manual E with auto off"), Test.Hero->TryStart("E"));
	Test.Advance(8.);
	TestEqual(TEXT("Q stayed off"), Test.Hero->Cooldown("Q"), 0.f);
	Test.Tower->ToggleAutomatic("R");
	Test.Advance(.02);
	TestEqual(TEXT("Automatic R waits for lethal"), Test.Hero->Cooldown("R"), 0.f);
	Test.Tower->ToggleAutomatic("W");
	Test.Advance(.02);
	TestTrue(TEXT("Automatic W primes"), Test.Hero->Cooldown("W") > 0.f);
	TestFalse(TEXT("W does not enable attacks"), Test.Hero->IsAutomatic("Attack"));
	Test.Tower->Command("ToggleAttack");
	TestTrue(TEXT("ToggleAttack enables basic attacks"), Test.Hero->IsAutomatic("Attack"));
	Test.Advance(.02);
	TestTrue(TEXT("Independent AA"), Test.Hero->Cooldown("Attack") > 0.f);
	TestTrue(TEXT("R still on"), Test.Hero->IsAutomatic("R"));
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDTargetOrderTest, "SimpleTD.Combat.Defense.TargetOrder", DefenseFlags)
bool FTDTargetOrderTest::RunTest(const FString& Parameters)
{
	FDefenseFixture Test;
	auto* Near = Test.Spawn(100.)->GetCombat();
	auto* Far = Test.Spawn(200.)->GetCombat();
	Near->InitializeCombat({{ETDStat::MaxHealth, 90.f}, {ETDStat::AttackDamage, 80.f}});
	Far->InitializeCombat({{ETDStat::MaxHealth, 120.f}, {ETDStat::AttackDamage, 10.f}}, ETDUnitRank::Elite);

	auto* Attack = NewObject<UTDGA_Attack>(Test.Tower);
	for (ETDTargetOrder Order : {ETDTargetOrder::Nearest, ETDTargetOrder::HighestHealth, ETDTargetOrder::LowestHealth,
		ETDTargetOrder::HighestAttackDamage, ETDTargetOrder::HighestRank})
	{
		Attack->TargetOrder = Order;
		auto* Expected = Order == ETDTargetOrder::HighestHealth || Order == ETDTargetOrder::HighestRank ? Far : Near;
		TestTrue(TEXT("Selection uses GA defaults"), Attack->SelectAutomaticTarget(*Test.Hero) == Expected);
	}
	Test.Hero->SetAutomatic("R", true);
	Test.Advance(.02);
	Test.Advance(.85);
	TestTrue(TEXT("R selects highest eligible rank"), Near->IsAlive() && !Far->IsAlive());
	Test.Hero->SetAutomatic("R", false);
	Test.Advance(.55);
	TestFalse(TEXT("Manual target also respects rank"), Test.Hero->TryStart("R", Near));
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDBleedGrantTest, "SimpleTD.Combat.Defense.BleedGrant", DefenseFlags)
bool FTDBleedGrantTest::RunTest(const FString& Parameters)
{
	FDefenseFixture Test;
	UTDCombatComponent* Unit = Test.Spawn(200.)->GetCombat();
	Unit->InitializeCombat({{ETDStat::MaxHealth, 10000.f}});
	auto* Spec = Test.Hero->FindGranted(UTDGA_Bleed::StaticClass());
	if (!TestNotNull(TEXT("Native bleed GA granted"), Spec))
	{
		return false;
	}
	TestTrue(TEXT("Passive icon tracks the buff"), Test.Tower->GetPassiveStatus() == TDStatus::BloodRage);
	TestFalse(TEXT("Bleed waits for its event"), Spec->IsActive());
	TestFalse(TEXT("Bleed has no input slot"), Test.Hero->TryStart("Bleed"));
	const auto PassiveClass = Spec->Ability->GetClass();
	Test.Hero->ClearAbility(Spec->Handle);
	TestTrue(TEXT("Attack without bleed"), Test.Hero->TryStart("Attack"));
	Test.Advance(.9);
	TestEqual(TEXT("No effect after revoke"), Unit->GetStacks(TDStatus::Bleed), 0);
	TestTrue(TEXT("Grant bleed again"), Test.Hero->Grant(PassiveClass));
	TestTrue(TEXT("Attack with bleed"), Test.Hero->TryStart("Attack"));
	Test.Advance(.9);
	TestEqual(TEXT("One event applies one stack"), Unit->GetStacks(TDStatus::Bleed), 1);
	Test.Advance(1.1);
	TestEqual(TEXT("Periodic damage does not trigger itself"), Unit->GetStacks(TDStatus::Bleed), 1);
	TestEqual(TEXT("Two attacks and one GE tick"), Unit->GetVitals().Health, 9837.4f, .01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDSweepNotifyTest, "SimpleTD.Combat.Defense.SweepMontage", DefenseFlags)
bool FTDSweepNotifyTest::RunTest(const FString& Parameters)
{
	FDefenseFixture Test;
	UTDCombatComponent* Leaving = Test.Spawn(180.)->GetCombat();
	UTDCombatComponent* Entering = Test.Spawn(450.)->GetCombat();
	UTDCombatComponent* Staying = Test.Spawn(220.)->GetCombat();
	Test.Hero->ApplyHit(Test.Hero->MakeHit(200.f, ETDDamageType::True, {}));
	if (!TestTrue(TEXT("Q starts"), Test.Hero->TryStart("Q")))
	{
		return false;
	}
	UAnimInstance* Instance = Test.Tower->FindComponentByClass<USkeletalMeshComponent>()->GetAnimInstance();
	const UAnimMontage* Active = Instance ? Instance->GetCurrentActiveMontage() : nullptr;
	if (!TestNotNull(TEXT("Server plays a montage without any HUD"), Active))
	{
		return false;
	}
	float ImpactTime = 0.f;
	float UnlockTime = 0.f;
	for (const FAnimNotifyEvent& Event : Active->Notifies)
	{
		const UTDAnimNotify_AbilityEvent* Notify = Cast<UTDAnimNotify_AbilityEvent>(Event.Notify);
		if (!Notify)
		{
			continue;
		}
		TestTrue(TEXT("Notify enabled on dedicated servers"), Event.bTriggerOnDedicatedServer != 0);
		if (Notify->EventTag == TDAbilityEvent::Impact)
		{
			ImpactTime = Event.GetTime();
		}
		else if (Notify->EventTag == TDAbilityEvent::RecoveryEnd)
		{
			UnlockTime = Event.GetTime();
		}
	}
	if (!TestTrue(TEXT("Ordered montage markers"), ImpactTime > 0.f && UnlockTime > ImpactTime))
	{
		return false;
	}
	FGameplayEventData Signal;
	Signal.EventTag = TDAbilityEvent::Impact;
	Signal.Instigator = Test.Tower;
	Test.Hero->HandleGameplayEvent(Signal.EventTag, &Signal);
	Test.Advance(ImpactTime - .03f);
	TestEqual(TEXT("No damage in windup"), Staying->GetVitals().Health, 253.f);
	Leaving->GetOwner()->SetActorLocation(FVector(600, 0, 34));
	Entering->GetOwner()->SetActorLocation(FVector(140, 0, 34));
	Test.Advance(.05);
	Signal.OptionalObject = Active;
	Test.Hero->HandleGameplayEvent(Signal.EventTag, &Signal);
	TestEqual(TEXT("Duplicate impact cannot cause extra damage"), Staying->GetVitals().Health, 253.f - 130.f / 1.144f, .01f);
	TestEqual(TEXT("Moved out before contact"), Leaving->GetVitals().Health, 253.f);
	TestEqual(TEXT("Moved in before contact"), Entering->GetStacks(TDStatus::Bleed), 1);
	TestEqual(TEXT("One hit on stationary target"), Staying->GetStacks(TDStatus::Bleed), 1);
	TestEqual(TEXT("Heal once per affected enemy"), Test.Hero->GetVitals().Health, 868.f);
	TestTrue(TEXT("Recovery lock still active"), Test.Hero->IsBusy());
	Test.Advance(UnlockTime - ImpactTime);
	TestFalse(TEXT("Recovery marker releases cast before clip ends"), Test.Hero->IsBusy());
	TestTrue(TEXT("Cooldown still applies after recovery"), Test.Hero->Cooldown("Q") > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDSweepCancelTest, "SimpleTD.Combat.Defense.InterruptSweep", DefenseFlags)
bool FTDSweepCancelTest::RunTest(const FString& Parameters)
{
	FDefenseFixture Test;
	UTDCombatComponent* Unit = Test.Spawn(180.)->GetCombat();
	TestTrue(TEXT("Start Q"), Test.Hero->TryStart("Q"));
	Test.Advance(.25);
	Test.Hero->Stagger(*Unit, .15f, true);
	TestFalse(TEXT("Interrupt releases cast"), Test.Hero->IsBusy());
	Test.Advance(1.6);
	TestEqual(TEXT("Cancelled Q cannot hit later"), Unit->GetVitals().Health, 253.f);
	TestEqual(TEXT("No residual stack"), Unit->GetStacks(TDStatus::Bleed), 0);
	Test.Advance(7.3);
	TestTrue(TEXT("Can cast again via native GAS"), Test.Hero->TryActivateAbilityByClass(Test.Hero->FindSlot("Q")->GetClass()));
	Test.Advance(1.);
	TestEqual(TEXT("Old listener detached"), Unit->GetStacks(TDStatus::Bleed), 1);
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDTowerAim, "SimpleTD.Combat.Defense.TowerAim", DefenseFlags)
bool FTDTowerAim::RunTest(const FString& Parameters)
{
	for (const FTDHeroEntry& Row : ATDDefenseMode::GetRoster())
	{
		FDefenseFixture Test(Row.Id);
		ATDCubeEnemy* Target = Test.Spawn(130);
		Target->SetActorLocation(FVector(0., -130., 34.));
		TestTrue(TEXT("Attack begins"), Test.Hero->TryStart("Attack", Target->GetCombat()));
		TestTrue(TEXT("Face locked victim at windup"), Test.Tower->GetActorForwardVector().Equals(-FVector::RightVector, .001));
		TestTrue(TEXT("Tower remains stationary"), Test.Tower->GetActorLocation().IsNearlyZero());
		Target->SetActorLocation(FVector(130., 0., 34.));
		for (int32 Frame = 0; Frame < 60; ++Frame)
		{
			Test.Advance(1. / 30.);
		}
		TestTrue(TEXT("Impact follows a displaced victim"), Test.Tower->GetActorForwardVector().Equals(FVector::ForwardVector, .001));
		Target->SetActorLocation(FVector(0., 130., 34.));
		Test.Hero->SetAutomatic(TEXT("Attack"), true);
		Test.Advance(.1);
		TestTrue(TEXT("Automatic attack turns to the opposite side"), Test.Tower->GetActorForwardVector().Equals(FVector::RightVector, .001));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDBashLanding, "SimpleTD.Combat.Sineva.BashLanding", DefenseFlags)
bool FTDBashLanding::RunTest(const FString& Parameters)
{
	FDefenseFixture Test("Sineva");
	ATDCubeEnemy* Target = Test.Spawn(105);
	Target->DispatchBeginPlay();
	UTDMonsterMesh::Install(*Target);
	UTDMonsterMesh* Mesh = Target->FindComponentByClass<UTDMonsterMesh>();
	const auto* Bash = CastChecked<UTDGA_ShieldBash>(Test.Hero->FindSlot("E"));
	UTDCombatComponent* Unit = Target->GetCombat();
	Target->Tick(.01f);
	TestTrue(TEXT("Enemy winding up"), Target->IsWindingUp());
	TestTrue(TEXT("Bash starts"), Test.Hero->TryStart("E", Unit));
	Test.Advance(.02);
	TestFalse(TEXT("Windup interrupted"), Target->IsWindingUp());
	const float Seconds = Bash->KnockbackTime + Bash->RecoveryTime;
	TestEqual(TEXT("One second of flight"), Bash->KnockbackTime, 1.f);
	TestEqual(TEXT("Two seconds to stand"), Bash->RecoveryTime, 2.f);
	TestTrue(TEXT("No action during flight"), Unit->HasStatus(TDCombat::BlockAbilities) && Unit->HasStatus(TDCombat::BlockAttacks));
	TestEqual(TEXT("Fixed knockdown despite tenacity"), Unit->Clock(TDCombat::Knockdown).Key, Seconds, .03f);
	auto Motion = [Mesh]()
	{
		Mesh->TickComponent(.01f, LEVELTICK_All, nullptr);
		UAnimSingleNodeInstance* Anim = Mesh->GetSingleNodeInstance();
		return GetNameSafe(Anim ? Anim->GetAnimationAsset() : nullptr);
	};
	Test.Step(Bash->KnockbackTime * .5, *Target);
	TestTrue(TEXT("Moving up and away"), FMath::IsNearlyEqual(Target->GetActorLocation().Z, 34. + Bash->KnockbackHeight, .1) && Target->GetActorLocation().X > 105.);
	TestTrue(TEXT("Airborne pose"), Motion().EndsWith(TEXT("_Airborne")));
	Test.Step(Bash->KnockbackTime * .5 + .01, *Target);
	TestTrue(TEXT("Lands at ground height"), Target->GetActorLocation().Equals(FVector(105. + Bash->KnockbackDistance, 0., 34.), .1));
	TestTrue(TEXT("Landing and recovery"), Motion().EndsWith(TEXT("_Land")));
	TestTrue(TEXT("Falls on its side"), FMath::Abs(Mesh->GetUpVector().Z) < .2);
	TestFalse(TEXT("No attacks during recovery"), Unit->TryStart("Strike", Test.Hero));
	TestTrue(TEXT("No casting or walking"), Unit->HasStatus(TDCombat::BlockAbilities) && Unit->HasStatus(TDCombat::BlockMovement));
	Test.Step(Bash->RecoveryTime - .1f, *Target);
	TestTrue(TEXT("Still down near the end of recovery"), Unit->HasStatus(TDCombat::BlockAttacks));
	Test.Step(.16f, *Target);
	Motion();
	TestTrue(TEXT("Upright at the end of recovery"), Mesh->GetUpVector().Z > .99);
	TestTrue(TEXT("Enemy resumes approach after knockback"), Target->IsApproaching() && !Unit->HasStatus(TDCombat::Knockdown));
	TestEqual(TEXT("Interrupted strike never landed"), Test.Hero->GetVitals().Health, 1000.f);
	return true;
}
#endif
