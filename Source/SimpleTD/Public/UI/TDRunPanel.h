#pragma once

#include "Blueprint/UserWidget.h"
#include "GameFramework/HUD.h"
#include "TDRunPanel.generated.h"

class ATDDefenseTower;
class UTDHeroSelectPanel;
class UTexture2D;
struct FTDGrantedSkill;

// The Widget Blueprint owns its controls, their appearance and click bindings.
UCLASS(Abstract, Blueprintable)
class SIMPLETD_API UTDRunPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 RowsPerPage = 7;
	void Observe(ATDDefenseTower& InTower);
	virtual void NativeDestruct() override;

	UFUNCTION(BlueprintImplementableEvent, Category="Run")
	void RefreshStats();

	UFUNCTION(BlueprintImplementableEvent, Category="Run")
	void RefreshVitals();

	UFUNCTION(BlueprintImplementableEvent, Category="Run")
	void RefreshClocks();

	UFUNCTION(BlueprintPure, Category="Run")
	float ClockFraction(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Run")
	FText ClockLabel(int32 Index) const;

	UFUNCTION(BlueprintCallable, Category="Run")
	void SelectGroup(int32 Index);

	UFUNCTION(BlueprintPure, Category="Run")
	FText GroupTitle(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Run")
	FText GroupHint() const;

	UFUNCTION(BlueprintPure, Category="Run")
	FText StatName(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Run")
	ESlateVisibility RowVisibility(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Run")
	FText StatValue(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Run")
	FText StatLevel(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Run")
	FText Price(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Run")
	bool Available(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Run")
	FText Wallet() const;

	UFUNCTION(BlueprintPure, Category="Run")
	FText VitalText() const;

	UFUNCTION(BlueprintPure, Category="Run")
	float HealthRatio() const;

	UFUNCTION(BlueprintPure, Category="Run")
	FText ModeText() const;

	UFUNCTION(BlueprintCallable, Category="Run")
	void Purchase(int32 Index);

	UFUNCTION(BlueprintCallable, Category="Run")
	void ChangeMode();

	UFUNCTION(BlueprintCallable, Category="Run")
	void ToggleAuto(int32 Index);

	UFUNCTION(BlueprintPure, Category="Run")
	FText AutoLabel(int32 Index) const;

	UFUNCTION(BlueprintImplementableEvent, Category="Run|Guide")
	void RefreshIdentity();

	UFUNCTION(BlueprintImplementableEvent, Category="Run|Guide")
	void RefreshTip();

	UFUNCTION(BlueprintPure, Category="Run|Guide")
	UTexture2D* SkillIcon(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Run|Guide")
	UTexture2D* HeroPortrait() const;

	UFUNCTION(BlueprintPure, Category="Run|Guide")
	FText HeroTitle() const;

	UFUNCTION(BlueprintCallable, Category="Run|Guide")
	void InspectSkill(int32 Index);

	UFUNCTION(BlueprintCallable, Category="Run|Guide")
	void DismissSkill();

	UFUNCTION(BlueprintPure, Category="Run|Guide")
	ESlateVisibility TipVisibility() const;

	UFUNCTION(BlueprintPure, Category="Run|Guide")
	FText TipTitle() const;

	UFUNCTION(BlueprintPure, Category="Run|Guide")
	FText TipInfo() const;

	UFUNCTION(BlueprintPure, Category="Run|Guide")
	FText TipBody() const;

	UFUNCTION(BlueprintPure, Category="Run|Guide")
	FText TipAction() const;

private:
	FString Shortcut(FName Command) const;
	const FTDGrantedSkill* InspectedSkill() const;
	int32 InspectedIndex = INDEX_NONE;
	void UpdateClocks();
	int32 RowStat(int32 Row) const;
	int32 ActiveGroup = -1;
	int32 Page = 0;
	TArray<int32> GroupStats;
	FTimerHandle ClockTimer;
	TWeakObjectPtr<ATDDefenseTower> Tower;
};

UCLASS()
class SIMPLETD_API ATDDefenseHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void AttachPanel();

	UFUNCTION()
	void PawnChanged(APawn* Previous, APawn* Current);

	UPROPERTY()
	TObjectPtr<UTDHeroSelectPanel> Selection;


	UPROPERTY()
	TObjectPtr<UTDRunPanel> Panel;
	FDelegateHandle EnemySpawned;
	FTimerHandle WaitForPawn;
};
