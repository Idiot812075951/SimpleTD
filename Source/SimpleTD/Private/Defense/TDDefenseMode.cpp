#include "Defense/TDDefenseMode.h"

#include "Combat/TDCombatComponent.h"
#include "Defense/TDCubeEnemy.h"
#include "Defense/TDDefenseController.h"
#include "Defense/TDDefenseTower.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "UI/TDRunPanel.h"

#if WITH_EDITOR
static TAutoConsoleVariable<FString> CVarPIEHero(
	TEXT("SimpleTD.PIEHero"), TEXT("None"),
	TEXT("Roster ID for unassigned players in PIE. None opens hero selection unless the map has a preset."));
#endif

ATDDefenseMode::ATDDefenseMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ATDDefenseController::StaticClass();
	HUDClass = ATDDefenseHUD::StaticClass();
}

const TArray<FTDHeroEntry>& ATDDefenseMode::GetRoster()
{
	return GetDefault<ATDDefenseMode>()->Roster;
}

TSubclassOf<ATDDefenseTower> ATDDefenseMode::ResolveHero(FName Id)
{
	const auto& Entries = GetRoster();
	const auto* Match = Entries.FindByPredicate([Id](const FTDHeroEntry& Entry) { return Entry.Id == Id; });
	if (!Match && !Entries.IsEmpty())
	{
		Match = &Entries[0];
	}
	return Match ? Match->Tower.LoadSynchronous() : nullptr;
}

FString ATDDefenseMode::InitNewPlayer(APlayerController* NewPlayer, const FUniqueNetIdRepl& UniqueId,
	const FString& Options, const FString& Portal)
{
	const FString Error = Super::InitNewPlayer(NewPlayer, UniqueId, Options, Portal);
	const FString Choice = UGameplayStatics::ParseOption(Options, TEXT("Hero"));
	if (Error.IsEmpty() && !Choice.IsEmpty())
	{
		PlayerChoices.Add(NewPlayer, FName(*Choice));
	}
	return Error;
}

UClass* ATDDefenseMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	const FName* Choice = PlayerChoices.Find(InController);
	return Choice ? ResolveHero(*Choice).Get() : nullptr;
}

bool ATDDefenseMode::PlayerCanRestart_Implementation(APlayerController* Player)
{
	return PlayerChoices.Contains(Player) && Super::PlayerCanRestart_Implementation(Player);
}

void ATDDefenseMode::Logout(AController* Exiting)
{
	PlayerChoices.Remove(Exiting);
	Super::Logout(Exiting);
}

bool ATDDefenseMode::ChooseHero(ATDDefenseController& Player, FName Id)
{
	if (!Player.IsChoosingHero() || Player.GetPawn() || PlayerChoices.Contains(&Player) || Id.IsNone())
	{
		return false;
	}
	const FTDHeroEntry* Entry = GetRoster().FindByPredicate([Id](const FTDHeroEntry& Hero) { return Hero.Id == Id; });
	if (!Entry || !Entry->Tower.LoadSynchronous())
	{
		return false;
	}
	PlayerChoices.Add(&Player, Id);
	JoinDefense(&Player);
	if (!Player.GetPawn())
	{
		PlayerChoices.Remove(&Player);
		return false;
	}
	Player.SetChoosingHero(false);
	return true;
}

APawn* ATDDefenseMode::SpawnDefaultPawnAtTransform_Implementation(AController* Player, const FTransform& Transform)
{
	// Multiple connections may share a PlayerStart. Use the nearest free position on either side.
	FTransform Spot = Transform;
	for (int32 Slot = 0; ; ++Slot)
	{
		const int32 Offset = Slot % 2 ? (Slot + 1) / 2 : -Slot / 2;
		Spot.SetLocation(Transform.GetLocation() + FVector(0., Offset * FMath::Max(TowerSpacing, 100.f), 0.));
		bool bOccupied = false;
		for (TActorIterator<ATDDefenseTower> It(GetWorld()); It; ++It)
		{
			if (FVector::DistSquared2D(It->GetActorLocation(), Spot.GetLocation()) < FMath::Square(100.))
			{
				bOccupied = true;
				break;
			}
		}
		if (!bOccupied)
		{
			return Super::SpawnDefaultPawnAtTransform_Implementation(Player, Spot);
		}
	}
}

void ATDDefenseMode::StartPlay()
{
	Super::StartPlay();
	if (!GetWorldTimerManager().IsTimerActive(NextGroup))
	{
		SpawnGroup();
	}
}

void ATDDefenseMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	if (MustSpectate(NewPlayer) || NewPlayer->GetPawn())
	{
		return;
	}
	FName Requested = PlayerChoices.FindRef(NewPlayer);
	if (Requested.IsNone())
	{
		Requested = FName(*UGameplayStatics::ParseOption(OptionsString, TEXT("Hero")));
	}
#if WITH_EDITOR
	if (Requested.IsNone() && GetWorld()->WorldType == EWorldType::PIE)
	{
		Requested = FName(*CVarPIEHero.GetValueOnGameThread());
	}
#endif
	if (Requested.IsNone())
	{
		Requested = DefaultHero;
	}
	if (Requested.IsNone() || !GetRoster().ContainsByPredicate([Requested](const FTDHeroEntry& Entry) { return Entry.Id == Requested; }))
	{
		PlayerChoices.Remove(NewPlayer);
		CastChecked<ATDDefenseController>(NewPlayer)->SetChoosingHero(true);
		return;
	}
	PlayerChoices.Add(NewPlayer, Requested);
	JoinDefense(NewPlayer);
	if (!NewPlayer->GetPawn())
	{
		PlayerChoices.Remove(NewPlayer);
		CastChecked<ATDDefenseController>(NewPlayer)->SetChoosingHero(true);
	}
}

void ATDDefenseMode::JoinDefense(APlayerController* NewPlayer)
{
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
	ATDDefenseTower* Tower = Cast<ATDDefenseTower>(NewPlayer->GetPawn());
	if (!Tower || !GetWorld()->HasBegunPlay())
	{
		return;
	}
	// Dedicated servers can start the world before the first player has a pawn.
	for (TActorIterator<ATDCubeEnemy> It(GetWorld()); It; ++It)
	{
		Tower->GetCombat()->Track(It->GetCombat());
	}
	if (!GetWorldTimerManager().IsTimerActive(NextGroup))
	{
		SpawnGroup();
	}
}

void ATDDefenseMode::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(NextGroup);
	Super::EndPlay(Reason);
}

void ATDDefenseMode::SpawnGroup()
{
	TArray<ATDDefenseTower*> Living;
	for (TActorIterator<ATDDefenseTower> It(GetWorld()); It; ++It)
	{
		if (It->GetCombat()->IsAlive())
		{
			Living.Add(*It);
		}
	}
	if (Living.IsEmpty())
	{
		return;
	}
	const int32 Count = FMath::Clamp(GroupSize, 1, 32);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		ATDDefenseTower* Goal = Living[Spawned % Living.Num()];
		const double Angle = 2.57 + Spawned * 2.399963;
		const FVector Center = Goal->GetActorLocation();
		const FVector Location(Center.X + FMath::Cos(Angle) * 705., Center.Y + FMath::Sin(Angle) * 705., 34.);
		ATDCubeEnemy* Enemy = GetWorld()->SpawnActor<ATDCubeEnemy>(Location, FRotator::ZeroRotator);
		if (!Enemy)
		{
			continue;
		}
		const int32 Number = Spawned + 1;
		const ETDUnitRank Rank = Number % 20 == 0 ? ETDUnitRank::Boss :
			Number % 5 == 0 ? ETDUnitRank::Elite : ETDUnitRank::Normal;
		// Alternate the four ordinary attackers between each pair of rank milestones.
		Enemy->StartApproach(*Goal, Wave(), Rank, Number % 5 == 2 || Number % 5 == 4, AttackMultiplier);
		for (ATDDefenseTower* Tower : Living)
		{
			Tower->GetCombat()->Track(Enemy->GetCombat());
		}
		++Spawned;
	}
	GetWorldTimerManager().SetTimer(NextGroup, this, &ATDDefenseMode::SpawnGroup, FMath::Max(.82f, 2.75f - .17f * Wave()));
}
