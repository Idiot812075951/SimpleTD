#pragma once

#include "GameFramework/PlayerController.h"
#include "TDDefenseController.generated.h"

// The owning connection can submit a roster ID before it has a pawn.
UCLASS()
class SIMPLETD_API ATDDefenseController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	bool IsChoosingHero() const { return bChoosingHero; }
	void SetChoosingHero(bool bChoosing);

	UFUNCTION(Server, Reliable)
	void ServerChooseHero(FName HeroId);

	FSimpleMulticastDelegate OnSelectionChanged;
	FSimpleMulticastDelegate OnSelectionRejected;

private:
	virtual void SetupInputComponent() override;
	void HandleKey(FKey Key);

	UPROPERTY(ReplicatedUsing=OnRep_ChoosingHero)
	bool bChoosingHero = false;

	UFUNCTION()
	void OnRep_ChoosingHero();

	UFUNCTION(Client, Reliable)
	void ClientSelectionRejected();
};
