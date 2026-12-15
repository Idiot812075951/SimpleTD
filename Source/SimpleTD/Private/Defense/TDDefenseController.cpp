#include "Defense/TDDefenseController.h"

#include "Defense/TDDefenseMode.h"
#include "Defense/TDDefenseTower.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

void ATDDefenseController::SetupInputComponent()
{
	Super::SetupInputComponent();
	for (const FKey& Key : {EKeys::Q, EKeys::W, EKeys::E, EKeys::R, EKeys::T, EKeys::SpaceBar, EKeys::Enter})
	{
		InputComponent->BindKey(Key, IE_Pressed, this, &ThisClass::HandleKey);
	}
}

void ATDDefenseController::HandleKey(FKey Key)
{
	if (ATDDefenseTower* Tower = GetPawn<ATDDefenseTower>())
	{
		Tower->Command(Key == EKeys::SpaceBar ? FName(TEXT("Attack")) : Key.GetFName());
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
