#include "Defense/TDDefenseController.h"

#include "Defense/TDDefenseMode.h"
#include "Defense/TDDefenseTower.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

void ATDDefenseController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputBindings.Bind(this, InputComponent, InputContext, this, &ThisClass::HandleAction);
}

void ATDDefenseController::EndPlay(const EEndPlayReason::Type Reason)
{
	InputBindings.Reset();
	Super::EndPlay(Reason);
}

void ATDDefenseController::HandleAction(FName Command)
{
	ATDDefenseTower* Tower = GetPawn<ATDDefenseTower>();
	if (!bChoosingHero && Tower)
	{
		Tower->Command(Command);
	}
}

void ATDDefenseController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATDDefenseController, bChoosingHero);
}

void ATDDefenseController::SetChoosingHero(bool bChoosing)
{
	if (HasAuthority() && bChoosingHero != bChoosing)
	{
		bChoosingHero = bChoosing;
		ForceNetUpdate();
		OnSelectionChanged.Broadcast();
	}
}

void ATDDefenseController::OnRep_ChoosingHero()
{
	OnSelectionChanged.Broadcast();
}

void ATDDefenseController::ServerChooseHero_Implementation(FName HeroId)
{
	ATDDefenseMode* Mode = GetWorld()->GetAuthGameMode<ATDDefenseMode>();
	if (bChoosingHero && (!Mode || !Mode->ChooseHero(*this, HeroId)))
	{
		ClientSelectionRejected();
	}
}

void ATDDefenseController::ClientSelectionRejected_Implementation()
{
	OnSelectionRejected.Broadcast();
}
