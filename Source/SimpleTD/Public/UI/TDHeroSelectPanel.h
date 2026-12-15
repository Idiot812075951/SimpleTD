#pragma once

#include "Blueprint/UserWidget.h"
#include "TDHeroSelectPanel.generated.h"

class ATDDefenseTower;
class UTexture2D;
struct FTDHeroEntry;

UCLASS(Abstract, Blueprintable)
class SIMPLETD_API UTDHeroSelectPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 CardsPerPage = 3;
	static constexpr int32 IconsPerCard = 5;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UFUNCTION(BlueprintImplementableEvent, Category="Selection")
	void RefreshSelection();

	UFUNCTION(BlueprintCallable, Category="Selection")
	void SelectCard(int32 Index);

	UFUNCTION(BlueprintCallable, Category="Selection")
	void NextPage();

	UFUNCTION(BlueprintCallable, Category="Selection")
	void ConfirmSelection();

	UFUNCTION(BlueprintPure, Category="Selection")
	FText HeroTitle(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Selection")
	FText HeroRole(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Selection")
	FText HeroSummary(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Selection")
	UTexture2D* HeroPortrait(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Selection")
	UTexture2D* SkillIcon(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Selection")
	ESlateVisibility CardVisibility(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Selection")
	ESlateVisibility PageVisibility() const;

	UFUNCTION(BlueprintPure, Category="Selection")
	FLinearColor CardTint(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Selection")
	FText CardState(int32 Index) const;

	UFUNCTION(BlueprintPure, Category="Selection")
	FText ConfirmLabel() const;

	UFUNCTION(BlueprintPure, Category="Selection")
	FText SelectionHint() const;

private:
	const FTDHeroEntry* Entry(int32 Index) const;
	const ATDDefenseTower* Hero(int32 Index) const;
	void ShowPage(int32 First);
	void Rejected();

	UPROPERTY(Transient)
	TArray<TSubclassOf<ATDDefenseTower>> PageClasses;

	int32 PageStart = 0;
	int32 Selected = 0;
	bool bPending = false;
	bool bRejected = false;
};
