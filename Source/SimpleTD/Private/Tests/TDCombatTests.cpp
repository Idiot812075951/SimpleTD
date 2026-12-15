#include "Combat/TDCombatComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/TDEffects.h"
#include "Hero/TDHeroSkills.h"
#include "Combat/TDAttributeSet.h"
#include "Defense/TDCubeEnemy.h"
#include "Defense/TDDefenseTower.h"
#include "Defense/TDDefenseMode.h"
#include "Hero/TDGA_Bleed.h"
#include "Components/SkeletalMeshComponent.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "Examples/TDAbilityExamples.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"

#if WITH_EDITOR
#include "Tests/NetTestHelpers.h"
#endif

namespace TDTests
{
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Equipment, "Effect.Test.Equipment");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Shred, "Effect.Test.Shred");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Root, "Effect.Test.Root");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Ability, "Ability.Test.Custom");

	constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	UTDCombatComponent& Spawn(UWorld* World, const FTDBaseStats& Stats = {{ETDStat::MaxHealth, 1000.f}})
	{
		UTDCombatComponent* Unit = World->SpawnActor<ATDCubeEnemy>()->GetCombat();
		Unit->InitializeCombat(Stats);
		return *Unit;
	}

	struct FArena
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);

		TGuardValue<uint64> RestoreFrame{GFrameCounter, GFrameCounter};

		FArena()
		{
			World->InitializeActorsForPlay(FURL());
			World->GetTimerManager().Tick(0.f);
		}

		~FArena()
		{
			World->DestroyWorld(false);
		}

		// Deterministic time jumps also simulate multiple missed frames.
		void Advance(double Seconds, UTDCombatComponent& Target)
		{
			World->TimeSeconds += Seconds;
			++GFrameCounter;
			World->GetTimerManager().Tick(Seconds);
			if (USkeletalMeshComponent* Mesh = Target.GetOwner()->FindComponentByClass<USkeletalMeshComponent>())
			{
				Mesh->TickAnimation(Seconds, false);
				Mesh->RefreshBoneTransforms();
			}
			Target.TickComponent(static_cast<float>(Seconds), LEVELTICK_All, &Target.PrimaryComponentTick);
		}
	};

}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDDamageTest, "SimpleTD.Combat.DamageAndDeath", TDTests::Flags)
bool FTDDamageTest::RunTest(const FString& Parameters)
{
	using namespace TDTests;
	FArena Arena;
	UTDCombatComponent& Source = Spawn(Arena.World, {{ETDStat::MaxHealth, 100}, {ETDStat::ArmorPenPercent, .2f}});
	UTDCombatComponent& Enemy = Spawn(Arena.World, {{ETDStat::MaxHealth, 105}, {ETDStat::Armor, 100}});
	const auto GearHandle = Source.ApplyStatus(Source, UTDGE_Penetration::StaticClass(), Equipment);
	TestEqual(TEXT("Two 20% penetrations"), Source.GetStat(ETDStat::ArmorPenPercent), .36f, .001f);
	FTDHit Hit = Source.MakeHit(150.f, ETDDamageType::Physical, Ability);
	TestEqual(TEXT("Effective armor 50"), Enemy.ApplyHit(Hit).HealthLost, 100.f, .001f);
	TestTrue(TEXT("Unequip"), Source.RemoveActiveGameplayEffect(GearHandle));
	TestEqual(TEXT("Rebuilt without drift"), Source.GetStat(ETDStat::ArmorPenPercent), .2f);
	int32 Deaths = 0;
	Enemy.OnDeath.AddLambda([&](const FTDHit&, const FTDDamageResult&) { ++Deaths; });
	Enemy.AddShield(20.f);
	Hit.Type = ETDDamageType::True;
	const FTDDamageResult Lethal = Enemy.ApplyHit(Hit);
	TestEqual(TEXT("Shield first"), Lethal.Absorbed, 20.f);
	TestEqual(TEXT("No overkill credit"), Lethal.HealthLost, 5.f, .001f);
	TestFalse(TEXT("Already dead"), Enemy.ApplyHit(Hit).Landed());
	TestEqual(TEXT("One death"), Deaths, 1);
	TestEqual(TEXT("No implicit resurrection"), Enemy.Heal(100.f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDStackTest, "SimpleTD.Combat.StacksAndTicks", TDTests::Flags)
bool FTDStackTest::RunTest(const FString& Parameters)
{
	using namespace TDTests;
	FArena Arena;
	auto& A = Spawn(Arena.World);
	auto& B = Spawn(Arena.World);
	auto& Enemy = Spawn(Arena.World);
	const FGameplayTag Burn = FGameplayTag::RequestGameplayTag(TEXT("Effect.Example.Burn"));
	Enemy.ApplyPeriodic(A.MakeHit(10.f, ETDDamageType::Magic, Ability), UTDGE_Burn::StaticClass(), Burn);
	Arena.Advance(.8, Enemy);
	Enemy.ApplyPeriodic(A.MakeHit(10.f, ETDDamageType::Magic, Ability), UTDGE_Burn::StaticClass(), Burn);
	Enemy.ApplyPeriodic(B.MakeHit(5.f, ETDDamageType::Magic, Ability), UTDGE_Burn::StaticClass(), Burn);
	Arena.Advance(.21, Enemy);
	TestEqual(TEXT("Refresh did not postpone tick"), Enemy.GetVitals().Health, 980.f);
	TestEqual(TEXT("A stacks"), Enemy.GetStacks(Burn, &A), 2);
	TestEqual(TEXT("B stacks"), Enemy.GetStacks(Burn, &B), 1);
	A.Grant(UTDGA_Finisher::StaticClass());
	A.Track(&Enemy);
	TestTrue(TEXT("Finish"), A.TryStart("Finisher", &Enemy));
	TestEqual(TEXT("Only A stacks count"), Enemy.GetVitals().Health, 905.f);
	for (int32 I = 0; I < 30; ++I)
	{
		Arena.Advance(.1, Enemy);
	}
	TestEqual(TEXT("Catch up incl. B expiry tick"), Enemy.GetVitals().Health, 850.f);
	TestFalse(TEXT("No expired records"), Enemy.HasStatus(Burn));
	int32 Pulses = 0;
	Enemy.OnDamaged.AddLambda([&](const FTDHit&, const FTDDamageResult&)
	{
		++Pulses;
		Enemy.RemoveEffects(Burn);
	});
	Enemy.ApplyPeriodic(A.MakeHit(10.f, ETDDamageType::Magic, Ability), UTDGE_Burn::StaticClass(), Burn);
	Arena.Advance(2.1, Enemy);
	TestEqual(TEXT("Pulse may remove itself"), Pulses, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDCoopTest, "SimpleTD.Combat.CoopCast", TDTests::Flags)
bool FTDCoopTest::RunTest(const FString& Parameters)
{
	using namespace TDTests;
	FArena Arena;
	auto& A = Spawn(Arena.World, {{ETDStat::MaxHealth, 100}, {ETDStat::MaxMana, 15},
		{ETDStat::MagicPenPercent, .25f}, {ETDStat::MagicPenFlat, 10}, {ETDStat::AbilityPower, 80}});
	auto& B = Spawn(Arena.World);
	auto& Enemy = Spawn(Arena.World, {{ETDStat::MaxHealth, 300}, {ETDStat::MagicResist, 80}});
	auto& Other = Spawn(Arena.World, {{ETDStat::MaxHealth, 300}, {ETDStat::MagicResist, 80}});
	A.Grant(UTDGA_Siphon::StaticClass());
	const auto Handle = A.ApplyStatus(A, UTDGE_Ring::StaticClass(), Equipment);
	A.OnAbilityEnded.AddLambda([&A](const FAbilityEndedData& End)
	{
		if (End.AbilityThatEnded->IsA<UTDGA_Siphon>() && !End.bWasCancelled)
		{
			A.AddShield(10.f);
		}
	});
	A.ApplyHit(B.MakeHit(50.f, ETDDamageType::True, Ability));
	TestFalse(TEXT("Reject empty"), A.TryStart("Siphon"));
	TestEqual(TEXT("Rejected cast is free"), A.GetVitals().Mana, 15.f);
	A.Track(&Enemy);
	A.Track(&Other);
	A.Track(&Enemy);
	TestTrue(TEXT("Cast"), A.TryStart("Siphon"));
	TestEqual(TEXT("One heal per distinct target"), A.GetVitals().Health, 58.f);
	TestEqual(TEXT("One proc per cast"), A.GetVitals().Shield, 10.f);
	TestEqual(TEXT("Mana paid once"), A.GetVitals().Mana, 5.f);
	TestTrue(TEXT("Cooldown"), A.Cooldown("Siphon") > 0.f);
	A.RemoveActiveGameplayEffect(Handle);
	Arena.Advance(1.01, Enemy);
	TestEqual(TEXT("Source snapshot survives unequip"), Enemy.GetVitals().Health, 208.f);
	Enemy.ApplyStatus(B, UTDGE_Shred::StaticClass(), Shred);
	Arena.Advance(2.01, Enemy);
	Arena.Advance(0., Other);
	TestEqual(TEXT("Team shred: 122"), Enemy.GetVitals().Health, 178.f);
	TestEqual(TEXT("Without shred: 116"), Other.GetVitals().Health, 184.f);
	TestFalse(TEXT("Insufficient mana after cooldown"), A.TryStart("Siphon", &Enemy));
	TestEqual(TEXT("No trigger from DOT"), A.GetVitals().Shield, 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDControlTest, "SimpleTD.Combat.ControlAndActions", TDTests::Flags)
bool FTDControlTest::RunTest(const FString& Parameters)
{
	using namespace TDTests;
	FArena Arena;
	ATDDefenseTower* Tower = Arena.World->SpawnActor<ATDDefenseTower>(ATDDefenseMode::ResolveHero(TEXT("Darius")));
	Tower->DispatchBeginPlay();
	UTDCombatComponent& A = *Tower->GetCombat();
	A.InitializeCombat({{ETDStat::MaxHealth, 100}, {ETDStat::MaxMana, 100}, {ETDStat::AttackDamage, 50}, {ETDStat::Tenacity, .3f}});
	auto& B = Spawn(Arena.World, {{ETDStat::MaxHealth, 500}, {ETDStat::MoveSpeed, 200}});
	A.Track(&B);
	Tower->GrantLoadout(A, false);
	if (const auto* Passive = A.FindGranted(UTDGA_Bleed::StaticClass()))
	{
		A.ClearAbility(Passive->Handle);
	}
	int32 Interrupts = 0;
	A.OnInterrupted.AddLambda([&Interrupts]() { ++Interrupts; });
	A.Stagger(B, 2.f, false);
	A.Stagger(B, .6f, true);
	TestEqual(TEXT("Two interrupts"), Interrupts, 2);
	Arena.Advance(.5, A);
	TestEqual(TEXT("Airborne ignores tenacity"), A.GetStacks(TDCombat::BlockAttacks), 2);
	Arena.Advance(.2, A);
	TestEqual(TEXT("Airborne expired"), A.GetStacks(TDCombat::BlockAttacks), 1);
	TestFalse(TEXT("Stun still blocks"), A.TryStart("Attack", &B));
	Arena.Advance(.71, A);
	TestFalse(TEXT("Stun ends after 1.4s"), A.HasStatus(TDCombat::BlockAttacks));

	A.ApplyStatus(B, UTDGE_Duration::StaticClass(), TDCombat::BlockMovement, 1.4f);
	TestTrue(TEXT("Root blocks movement"), A.HasStatus(TDCombat::BlockMovement));
	TestTrue(TEXT("Can prime while rooted"), A.TryStart("W"));
	TestTrue(TEXT("Can attack while rooted"), A.TryStart("Attack", &B));
	Arena.Advance(.61, A);
	TestEqual(TEXT("Enhanced attack"), B.GetVitals().Health, 430.f);
	TestEqual(TEXT("Slow"), B.GetStat(ETDStat::MoveSpeed), 20.f, .001f);
	Arena.Advance(.4, A);
	A.TryStart("Attack", &B);
	Arena.Advance(.41, A);
	TestEqual(TEXT("Charge consumed"), B.GetVitals().Health, 380.f);
	Arena.Advance(2.1, B);
	TestEqual(TEXT("Slow removed"), B.GetStat(ETDStat::MoveSpeed), 200.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDExtensionsTest, "SimpleTD.Combat.SpecialActions", TDTests::Flags)
bool FTDExtensionsTest::RunTest(const FString& Parameters)
{
	using namespace TDTests;
	FArena Arena;
	auto& A = Spawn(Arena.World, {{ETDStat::MaxHealth, 100}, {ETDStat::MaxMana, 200}});
	auto& B = Spawn(Arena.World);
	auto& C = Spawn(Arena.World);
	A.Track(&B);
	A.Track(&C);
	A.Grant(UTDGA_Arc::StaticClass());
	A.Grant(UTDGA_Brand::StaticClass());
	A.Grant(UTDGA_Displacement::StaticClass());
	A.Grant(UTDGA_Return::StaticClass());
	A.TryStart("Arc", &B);
	TestEqual(TEXT("Mana scaling"), B.GetVitals().Health, 960.f);
	TestEqual(TEXT("No spread"), C.GetVitals().Health, 1000.f);
	A.TryStart("Brand", &B);
	A.TryStart("Arc", &B);
	TestEqual(TEXT("Amplified"), B.GetVitals().Health, 900.f);
	TestEqual(TEXT("Spread"), C.GetVitals().Health, 940.f);
	A.TryStart("Arc", &B);
	TestEqual(TEXT("Mark consumed"), C.GetVitals().Health, 940.f);

	B.GetOwner()->SetActorLocation(FVector(500, 0, 0));
	A.TryStart("Displacement", &B);
	TestEqual(TEXT("Pull"), B.GetOwner()->GetActorLocation().X, 380.);
	TestTrue(TEXT("Interrupting control"), B.HasStatus(TDCombat::BlockAttacks));
	A.TryStart("Return", &B);
	TestEqual(TEXT("Teleport"), B.GetOwner()->GetActorLocation().X, 780.);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDLifecycleTest, "SimpleTD.Combat.EffectLifecycle", TDTests::Flags)
bool FTDLifecycleTest::RunTest(const FString& Parameters)
{
	using namespace TDTests;
	FArena Arena;
	auto& A = Spawn(Arena.World);
	auto& B = Spawn(Arena.World);
	auto& Enemy = Spawn(Arena.World);
	const auto First = Enemy.ApplyStatus(A, UTDGE_Shared::StaticClass(), Equipment);
	TestTrue(TEXT("Shared stack"), Enemy.ApplyStatus(B, UTDGE_Shared::StaticClass(), Equipment) == First);
	Enemy.ApplyStatus(A, UTDGE_Shared::StaticClass(), Equipment);
	TestEqual(TEXT("Stack cap"), Enemy.GetStat(ETDStat::AttackDamage), 20.f);
	Enemy.RemoveActiveGameplayEffect(First);
	const auto Second = Enemy.ApplyStatus(A, UTDGE_Independent::StaticClass(), Equipment);
	TestTrue(TEXT("Independent handles"), Enemy.ApplyStatus(A, UTDGE_Independent::StaticClass(), Equipment) != Second);
	TestEqual(TEXT("Both independent modifiers apply"), Enemy.GetStat(ETDStat::AttackDamage), 20.f);
	TestTrue(TEXT("Reset"), Enemy.InitializeCombat({{ETDStat::MaxHealth, 100}}));
	Enemy.ApplyStatus(A, UTDGE_Independent::StaticClass(), Equipment);
	TestFalse(TEXT("Stale handle cannot remove a new effect"), Enemy.RemoveActiveGameplayEffect(Second));
	TestEqual(TEXT("Only new modifier remains"), Enemy.GetStat(ETDStat::AttackDamage), 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDActivationTest, "SimpleTD.Combat.ActivationAndProcs", TDTests::Flags)
bool FTDActivationTest::RunTest(const FString& Parameters)
{
	using namespace TDTests;
	FArena Arena;
	auto& A = Spawn(Arena.World, {{ETDStat::MaxHealth, 100}, {ETDStat::MaxMana, 100}});
	auto& B = Spawn(Arena.World);
	int32 PrimaryHits = 0;
	A.OnDirectHit.AddLambda([&](UTDCombatComponent& Target, const FTDHit& Hit, const FTDDamageResult&)
	{
		++PrimaryHits;
		Target.ApplyHit(A.MakeHit(5.f, ETDDamageType::Magic, Hit.Ability, ETDHitKind::Secondary));
		TestFalse(TEXT("No recursive activation"), A.TryStart("Siphon"));
		if (PrimaryHits == 2)
		{
			A.SetRemoveAbilityOnEnd(A.FindAbilitySpecFromClass(UTDGA_Siphon::StaticClass())->Handle);
		}
	});
	TestTrue(TEXT("Grant"), A.Grant(UTDGA_Siphon::StaticClass()));
	TestFalse(TEXT("No duplicate grant"), A.Grant(UTDGA_Siphon::StaticClass()));
	TestFalse(TEXT("Predicate"), A.TryStart("Siphon"));
	TestEqual(TEXT("No cost on failed predicate"), A.GetVitals().Mana, 100.f);
	A.Track(&B);
	TestTrue(TEXT("Activated"), A.TryStart("Siphon"));
	TestFalse(TEXT("Cooldown rejects"), A.TryStart("Siphon"));
	Arena.Advance(.51, A);
	TestTrue(TEXT("Revoke inside callback"), A.TryStart("Siphon"));
	TestNull(TEXT("Revoked"), A.FindSlot("Siphon"));
	TestEqual(TEXT("No proc recursion"), PrimaryHits, 2);
	TestEqual(TEXT("Damage with procs"), B.GetVitals().Health, 870.f);
	TestEqual(TEXT("Paid twice"), A.GetVitals().Mana, 80.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDImmunityTest, "SimpleTD.Combat.PeriodicImmunity", TDTests::Flags)
bool FTDImmunityTest::RunTest(const FString& Parameters)
{
	using namespace TDTests;
	FArena Arena;
	auto& A = Spawn(Arena.World);
	auto& Target = Spawn(Arena.World);
	Target.InitializeCombat({{ETDStat::MaxHealth, 1000.f}}, ETDUnitRank::Boss);
	Target.ApplyPeriodic(A.MakeHit(8.f, ETDDamageType::Physical, Ability), UTDGE_Bleed::StaticClass(), Root);
	const auto Shield = Target.ApplyGameplayEffectToSelf(GetDefault<UTDGE_PeriodicImmunity>(), 1.f, Target.MakeEffectContext());
	Target.ApplyPeriodic(A.MakeHit(12.f, ETDDamageType::Magic, Ability), UTDGE_Burn::StaticClass(), Shred);
	Arena.Advance(1.01, Target);
	TestEqual(TEXT("Existing and new DoTs blocked"), Target.GetVitals().Health, 1000.f);
	TestEqual(TEXT("Mark remains"), Target.GetStacks(Root, &A), 1);
	Target.ApplyHit(A.MakeHit(70.f, ETDDamageType::Physical, Ability));
	TestEqual(TEXT("Direct damage allowed"), Target.GetVitals().Health, 930.f);
	Target.RemoveActiveGameplayEffect(Shield);
	Arena.Advance(1., Target);
	TestEqual(TEXT("Both pulses resume"), Target.GetVitals().Health, 910.f);
	return true;
}

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDReplicationTest, "SimpleTD.Combat.Network.AuthorityAndReplication", TDTests::Flags)
bool FTDReplicationTest::RunTest(const FString& Parameters)
{
	UE::Net::FTestWorlds Worlds;
	if (!TestTrue(TEXT("Server loaded"), Worlds.Server.IsLoaded())
		|| !TestTrue(TEXT("Two clients"), Worlds.CreateAndConnectClient() && Worlds.CreateAndConnectClient()))
	{
		return false;
	}
	auto& Server = TDTests::Spawn(Worlds.Server.GetWorld());
	if (!TestTrue(TEXT("Replicated component"), Worlds.TickUntil([&]()
	{
		// The helper requires a NetGUID before it can look up either replica.
		return Worlds.IsServerObjectReplicated(&Server) && Worlds.DoesReplicatedObjectExistOnClient(&Server, 0)
			&& Worlds.DoesReplicatedObjectExistOnClient(&Server, 1);
	})))
	{
		return false;
	}

	auto* First = Worlds.FindReplicatedObjectOnClient(&Server, 0);
	auto* Second = Worlds.FindReplicatedObjectOnClient(&Server, 1);
	if (!TestNotNull(TEXT("First replica"), First) || !TestNotNull(TEXT("Second replica"), Second))
	{
		return false;
	}
	TestEqual(TEXT("Client cannot add shield"), First->AddShield(500.f), 0.f);
	TestFalse(TEXT("Client cannot grant skills"), Second->Grant(UTDGA_Arc::StaticClass()));
	Server.Stagger(Server, .5f, false);
	Server.ApplyHit(Server.MakeHit(50.f, ETDDamageType::True, TDTests::Ability));
	TestTrue(TEXT("Both see hit and stun"), Worlds.TickUntil([&]()
	{
		return First->GetVitals().Health == 950.f && Second->GetVitals().Health == 950.f
			&& First->HasStatus(TDCombat::BlockAttacks) && Second->HasStatus(TDCombat::BlockAttacks);
	}));
	TestTrue(TEXT("Both see expiry"), Worlds.TickUntil([&]()
	{
		return !First->HasStatus(TDCombat::BlockAttacks) && !Second->HasStatus(TDCombat::BlockAttacks);
	}, 120));
	return true;
}
#endif
#endif
