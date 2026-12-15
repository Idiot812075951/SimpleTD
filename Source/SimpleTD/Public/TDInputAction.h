#pragma once

#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "TDInputAction.generated.h"

class APlayerController;
class UEnhancedInputLocalPlayerSubsystem;
class UInputMappingContext;

/** A digital action carries a gameplay command independently of the player's key bindings. */
UCLASS(BlueprintType)
class SIMPLETD_API UTDInputAction : public UInputAction
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	FName Command;
};

/** Owns only the context and callbacks installed for one local input receiver. */
struct SIMPLETD_API FTDInputBindings
{
	template<class T>
	void Bind(APlayerController* Player, UInputComponent* Input, const TSoftObjectPtr<UInputMappingContext>& Mapping,
		T* Receiver, void (T::*Handler)(FName))
	{
		for (const UTDInputAction* Action : Activate(Player, Input, Mapping))
		{
			Handles.Add(Component->BindAction(Action, ETriggerEvent::Started, Receiver, Handler, Action->Command).GetHandle());
		}
	}

	void Reset();
	FText KeyLabel(FName Command) const;

private:
	TArray<const UTDInputAction*> Activate(APlayerController* Player, UInputComponent* Input,
		const TSoftObjectPtr<UInputMappingContext>& Mapping);

	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> Subsystem;
	TWeakObjectPtr<UEnhancedInputComponent> Component;
	TWeakObjectPtr<UInputMappingContext> Context;
	TArray<uint32> Handles;
};
