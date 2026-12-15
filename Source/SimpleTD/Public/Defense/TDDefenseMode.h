#pragma once

#include "GameFramework/GameModeBase.h"
#include "TDDefenseMode.generated.h"

class ATDDefenseTower;
class ATDDefenseController;

USTRUCT()
struct FTDHeroEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FName Id;

	UPROPERTY()
	TSoftClassPtr<ATDDefenseTower> Tower;

	UPROPERTY()
	FText Role;

	UPROPERTY()
	FText Summary;
};

UCLASS(Config=Game)
class SIMPLETD_API ATDDefenseMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATDDefenseMode();

	UPROPERTY(EditDefaultsOnly, Category="Defense")
	FName DefaultHero;

	UPROPERTY(EditDefaultsOnly, Category="Defense", meta=(ClampMin="100"))
	float TowerSpacing = 380.f;

	static const TArray<FTDHeroEntry>& GetRoster();
	bool ChooseHero(ATDDefenseController& Player, FName Id);
	virtual void Logout(AController* Exiting) override;
	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override;
	virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* Player, const FTransform& Transform) override;
	static TSubclassOf<ATDDefenseTower> ResolveHero(FName Id = NAME_None);
	virtual FString InitNewPlayer(APlayerController* NewPlayer, const FUniqueNetIdRepl& UniqueId,
		const FString& Options, const FString& Portal) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual void StartPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(EditDefaultsOnly, Config, Category="Defense|Waves", meta=(ClampMin="1", ClampMax="32"))
	int32 GroupSize = 4;

	UPROPERTY(EditDefaultsOnly, Config, Category="Defense|Waves", meta=(ClampMin="0"))
	float AttackMultiplier = .32f;

	int32 Wave() const { return Spawned / FMath::Max(1, EnemiesPerWave) + 1; }

private:
	UPROPERTY(Config)
	int32 EnemiesPerWave = 30;

	UPROPERTY(Config)
	TArray<FTDHeroEntry> Roster;

	TMap<TWeakObjectPtr<AController>, FName> PlayerChoices;

	void JoinDefense(APlayerController* Player);
	void SpawnGroup();
	FTimerHandle NextGroup;
	int32 Spawned = 0;
};
