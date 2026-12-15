#pragma once

#include "GameFramework/PlayerController.h"
#include "TDInputAction.h"
#include "TDDefenseController.generated.h"

// The owning connection can submit a roster ID before it has a pawn.
UCLASS(Config=Game)
class SIMPLETD_API ATDDefenseController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	bool IsChoosingHero() const { return bChoosingHero; }
	void SetChoosingHero(bool bChoosing);
	FText KeyLabel(FName Command) const { return InputBindings.KeyLabel(Command); }

	UFUNCTION(Server, Reliable)
	void ServerChooseHero(FName HeroId);

	FSimpleMulticastDelegate OnSelectionChanged;
	FSimpleMulticastDelegate OnSelectionRejected;

private:
	UPROPERTY(Config)
	TSoftObjectPtr<UInputMappingContext> InputContext;

	FTDInputBindings InputBindings;

	virtual void SetupInputComponent() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	void HandleAction(FName Command);

	UPROPERTY(ReplicatedUsing=OnRep_ChoosingHero)
	bool bChoosingHero = false;

	UFUNCTION()
	void OnRep_ChoosingHero();

	UFUNCTION(Client, Reliable)
	void ClientSelectionRejected();
};
