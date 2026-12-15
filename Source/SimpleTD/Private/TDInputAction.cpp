#include "TDInputAction.h"

#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputMappingContext.h"

TArray<const UTDInputAction*> FTDInputBindings::Activate(APlayerController* Player, UInputComponent* Input,
	const TSoftObjectPtr<UInputMappingContext>& Mapping)
{
	Reset();
	if (!Player || !Player->GetLocalPlayer())
	{
		return {};
	}

	auto* LocalInput = Player->GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
	auto* EnhancedInput = Cast<UEnhancedInputComponent>(Input);
	auto* Loaded = Mapping.LoadSynchronous();
	if (!ensureMsgf(LocalInput && EnhancedInput && Loaded,
		TEXT("Cannot activate Enhanced Input context %s for %s"), *Mapping.ToString(), *Player->GetName()))
	{
		return {};
	}

	Subsystem = LocalInput;
	Component = EnhancedInput;
	Context = Loaded;
	TArray<const UTDInputAction*> Actions;
	for (const FEnhancedActionKeyMapping& Row : Context->GetMappings())
	{
		const auto* Action = Cast<UTDInputAction>(Row.Action.Get());
		if (ensureMsgf(Action && !Action->Command.IsNone(), TEXT("Missing command in %s"), *Context->GetName()))
		{
			// Several keys can drive the same action. Bind the action only once.
			Actions.AddUnique(Action);
		}
	}
	Subsystem->AddMappingContext(Context.Get(), 0);
	return Actions;
}

void FTDInputBindings::Reset()
{
	if (Component.IsValid())
	{
		for (uint32 Handle : Handles)
		{
			Component->RemoveBindingByHandle(Handle);
		}
	}
	if (Subsystem.IsValid() && Context.IsValid())
	{
		Subsystem->RemoveMappingContext(Context.Get());
	}
	Handles.Reset();
	Component.Reset();
	Subsystem.Reset();
	Context.Reset();
}

FText FTDInputBindings::KeyLabel(FName Command) const
{
	if (Subsystem.IsValid() && Context.IsValid())
	{
		for (const FEnhancedActionKeyMapping& Row : Context->GetMappings())
		{
			const auto* Action = Cast<UTDInputAction>(Row.Action.Get());
			if (Action && Action->Command == Command)
			{
				const TArray<FKey> Keys = Subsystem->QueryKeysMappedToAction(Action);
				return Keys.IsEmpty() ? FText::GetEmpty() : Keys[0].GetDisplayName();
			}
		}
	}
	return FText::GetEmpty();
}
