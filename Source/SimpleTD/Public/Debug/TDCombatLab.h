#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "AbilitySystemInterface.h"
#include "GameplayCueInterface.h"
#include "Engine/StaticMeshActor.h"
#include "TDCombatLab.generated.h"

class UTDCombatComponent;

UCLASS(NotBlueprintable)
class ATDLabUnit : public AStaticMeshActor, public IAbilitySystemInterface, public IGameplayCueInterface
{
	GENERATED_BODY()

public:
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void GameplayCueDefaultHandler(EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters) override;
};

// This game mode is only assigned to the empty test level.
UCLASS(NotBlueprintable)
class SIMPLETD_API ATDCombatLab : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATDCombatLab();
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// Both PIE keyboard input and the project MCP test tool use this entry point.
	bool RunCommand(FName Command);
	FString Describe() const;

private:
	friend class ATDCombatLabHUD;
	void ResetLab();
	UTDCombatComponent* SpawnTarget(const FVector& Position);

	UPROPERTY()
	TObjectPtr<UTDCombatComponent> Tower;

	UPROPERTY()
	TArray<TObjectPtr<UTDCombatComponent>> Targets;

	TArray<float> Windups;
	int32 Selected = 0;
	int32 Interrupts = 0;
	bool bAutoAttack = false;
	FString LastAction;
};

UCLASS(NotBlueprintable)
class ATDCombatLabHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
