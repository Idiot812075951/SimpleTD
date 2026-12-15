#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/TDCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Defense/TDCubeEnemy.h"
#include "Defense/TDDefenseMode.h"
#include "Defense/TDDefenseTower.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "TimerManager.h"

namespace TDTests
{
	constexpr auto DefenseFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	struct FDefenseFixture
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		ATDDefenseTower* Tower;
		TGuardValue<uint64> RestoreFrame{GFrameCounter, GFrameCounter};
		UTDCombatComponent* Hero = Tower->GetCombat();

		explicit FDefenseFixture(FName HeroId = TEXT("Darius"))
			: Tower(World->SpawnActor<ATDDefenseTower>(ATDDefenseMode::ResolveHero(HeroId)))
		{
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			Tower->DispatchBeginPlay();
			World->GetTimerManager().Tick(0.f);
			for (const FName Slot : {FName("Attack"), FName("Q"), FName("W"), FName("E"), FName("R")})
			{
				Hero->SetAutomatic(Slot, false);
			}
		}

		~FDefenseFixture()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		ATDCubeEnemy* Spawn(double Distance)
		{
			ATDCubeEnemy* Enemy = World->SpawnActor<ATDCubeEnemy>(FVector(Distance, 0, 34), FRotator::ZeroRotator);
			Enemy->StartApproach(*Tower, 1);
			Hero->Track(Enemy->GetCombat());
			return Enemy;
		}

		void Advance(double Seconds)
		{
			World->TimeSeconds += Seconds;
			++GFrameCounter;
			World->GetTimerManager().Tick(Seconds);
			USkeletalMeshComponent* Mesh = Tower->FindComponentByClass<USkeletalMeshComponent>();
			Mesh->TickAnimation(Seconds, false);
			Mesh->RefreshBoneTransforms();
			Hero->TickComponent(Seconds, LEVELTICK_All, &Hero->PrimaryComponentTick);
		}

		void Step(double Seconds, ATDCubeEnemy& Enemy)
		{
			Advance(Seconds);
			Enemy.GetCombat()->TickComponent(Seconds, LEVELTICK_All, &Enemy.GetCombat()->PrimaryComponentTick);
			Enemy.Tick(Seconds);
		}
	};
}

#endif
