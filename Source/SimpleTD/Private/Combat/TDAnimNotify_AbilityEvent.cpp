#include "Combat/TDAnimNotify_AbilityEvent.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

namespace TDAbilityEvent
{
	UE_DEFINE_GAMEPLAY_TAG(Impact, "Event.Ability.Impact");
	UE_DEFINE_GAMEPLAY_TAG(RecoveryEnd, "Event.Ability.RecoveryEnd");
}

FString UTDAnimNotify_AbilityEvent::GetNotifyName_Implementation() const
{
	return EventTag.IsValid() ? EventTag.ToString() : TEXT("TD Ability Event");
}

void UTDAnimNotify_AbilityEvent::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	if (!Owner || !Owner->HasAuthority() || !Owner->HasActorBegunPlay() || !EventTag.IsValid())
	{
		return;
	}
	UAnimInstance* Instance = MeshComp->GetAnimInstance();
	if (!Instance || Instance->GetCurrentActiveMontage() != Animation)
	{
		return;
	}
	FGameplayEventData Payload;
	Payload.Instigator = Owner;
	Payload.EventTag = EventTag;
	Payload.OptionalObject = Animation;
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Owner, EventTag, Payload);
}
