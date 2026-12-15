#include "Defense/TDCubeEnemy.h"

#include "Combat/TDCombatComponent.h"
#include "Combat/TDAttributeSet.h"
#include "Components/SceneComponent.h"
#include "Defense/TDDefenseTower.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

namespace
{
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Strike, "Ability.Enemy.Strike");
	constexpr double Reach = 175.;
}

UTDGA_EnemyStrike::UTDGA_EnemyStrike()
{
	Slot = TEXT("Strike");
	Id = Strike;
	bAttack = true;
	Range = Reach;
	CooldownSeconds = { 1.05f };
}

void UTDGA_EnemyStrike::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	Hit(Source, *Targets[0], Source.GetStat(ETDStat::AttackDamage), ETDDamageType::Physical);
}

UAbilitySystemComponent* ATDCubeEnemy::GetAbilitySystemComponent() const
{
	return Combat;
}

void ATDCubeEnemy::GameplayCueDefaultHandler(EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters)
{
	if (EventType == EGameplayCueEvent::Executed)
	{
		Combat->OnCue.Broadcast(Parameters);
	}
}

ATDCubeEnemy::ATDCubeEnemy()
{
	bReplicates = true;
	CreateDefaultSubobject<UTDAttributeSet>(TEXT("Attributes"));
	SetReplicateMovement(true);
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Body")));
	Combat = CreateDefaultSubobject<UTDCombatComponent>(TEXT("Combat"));
}

void ATDCubeEnemy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATDCubeEnemy, Goal);
	DOREPLIFETIME_CONDITION(ATDCubeEnemy, bRunner, COND_InitialOnly);
	DOREPLIFETIME(ATDCubeEnemy, StrikeAt);
}

double ATDCubeEnemy::CenterHeight(ETDUnitRank Rank)
{
	return Rank == ETDUnitRank::Boss ? 59. : Rank == ETDUnitRank::Elite ? 45.5 : 34.;
}

bool ATDCubeEnemy::IsApproaching() const
{
	return Goal.IsValid() && Goal->GetCombat()->IsAlive() && !Combat->HasStatus(TDCombat::BlockMovement) &&
		FVector::DistSquared2D(Goal->GetActorLocation(), GetActorLocation()) > Reach * Reach;
}

void ATDCubeEnemy::StartApproach(ATDDefenseTower& InGoal, int32 Wave, ETDUnitRank Rank, bool bIsRunner, float AttackMultiplier)
{
	const bool bBoss = Rank == ETDUnitRank::Boss;
	const bool bElite = Rank == ETDUnitRank::Elite;
	const float HealthFactor = bBoss ? 5.f : bElite ? 2.4f : 1.f;
	bRunner = bIsRunner && Rank == ETDUnitRank::Normal;
	FVector Spawn = GetActorLocation();
	Spawn.Z = CenterHeight(Rank);
	SetActorLocationAndRotation(Spawn, (InGoal.GetActorLocation() - Spawn).GetSafeNormal2D().Rotation());
	Goal = &InGoal;
	Combat->InitializeCombat({{ETDStat::MaxHealth, (225.f + 28.f * Wave) * HealthFactor}, {ETDStat::Armor, 18.f},
		{ETDStat::AttackDamage, (42.f + 5.f * Wave) * FMath::Max(0.f, AttackMultiplier) * (bBoss ? 1.6f : bElite ? 1.2f : 1.f)}, {ETDStat::MoveSpeed, 100.f + 3.f * Wave}, {ETDStat::Tenacity, .35f}}, Rank);
	Combat->Track(InGoal.GetCombat());
	Combat->Grant(UTDGA_EnemyStrike::StaticClass());
	Combat->OnInterrupted.AddUObject(this, &ATDCubeEnemy::Interrupt);
	Combat->OnDeath.AddUObject(this, &ATDCubeEnemy::Die);
}

void ATDCubeEnemy::EndPlay(const EEndPlayReason::Type Reason)
{
	Combat->OnInterrupted.RemoveAll(this);
	Combat->OnDeath.RemoveAll(this);
	Super::EndPlay(Reason);
}

void ATDCubeEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return;
	}
	if (!Combat->IsAlive() || !Goal.IsValid() || !Goal->GetCombat()->IsAlive())
	{
		Interrupt();
		return;
	}

	const FVector Offset = Goal->GetActorLocation() - GetActorLocation();
	const double Range = Offset.Size2D();
	if (Range > Reach)
	{
		Interrupt();
		if (!Combat->HasStatus(TDCombat::BlockMovement))
		{
			const double Step = FMath::Min<double>(Range - (Reach - 5.), DeltaSeconds * Combat->GetStat(ETDStat::MoveSpeed));
			AddActorWorldOffset(Offset.GetSafeNormal2D() * Step);
		}
		return;
	}

	if (!Goal->GetCombat()->IsTargetable() || Combat->HasStatus(TDCombat::BlockAttacks) || Combat->HasStatus(Strike))
	{
		Interrupt();
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (!IsWindingUp())
	{
		Combat->AddLooseGameplayTag(TDCombat::Windup);
		StrikeAt = Now + Windup;
		ForceNetUpdate();
	}
	else if (Now >= StrikeAt)
	{
		Interrupt();
		Combat->TryStart(TEXT("Strike"), Goal->GetCombat());
	}
}

void ATDCubeEnemy::Interrupt()
{
	if (IsWindingUp())
	{
		Combat->RemoveLooseGameplayTag(TDCombat::Windup);
		StrikeAt = 0.;
	}
}

void ATDCubeEnemy::Die(const FTDHit& Hit, const FTDDamageResult& Result)
{
	// Both direct hits and periodic damage carry the original source.
	if (UTDCombatComponent* Killer = Hit.Source.Get())
	{
		if (ATDDefenseTower* Tower = Cast<ATDDefenseTower>(Killer->GetOwner()))
		{
			Tower->CreditKill();
		}
	}
	Interrupt();
	SetActorTickEnabled(false);
	// Health is already zero, so this actor can no longer be selected or award gold.
	ForceNetUpdate();
	SetLifeSpan(CorpseSeconds);
}
