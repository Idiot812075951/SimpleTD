#pragma once

#include "Animation/AnimNotifies/AnimNotify.h"
#include "NativeGameplayTags.h"
#include "TDAnimNotify_AbilityEvent.generated.h"

namespace TDAbilityEvent
{
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Impact);
	SIMPLETD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(RecoveryEnd);
}

UCLASS(meta=(DisplayName="TD Ability Event"))
class SIMPLETD_API UTDAnimNotify_AbilityEvent : public UAnimNotify
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category="Ability", meta=(Categories="Event.Ability"))
	FGameplayTag EventTag;

	virtual FString GetNotifyName_Implementation() const override;
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
};
