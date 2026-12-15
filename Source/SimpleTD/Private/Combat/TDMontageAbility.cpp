#include "Combat/TDMontageAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Animation/AnimMontage.h"
#include "Combat/TDAnimNotify_AbilityEvent.h"
#include "Combat/TDCombatComponent.h"
#include "GameFramework/Actor.h"

UTDMontageAbility::UTDMontageAbility()
{
	ImpactCue = TDCombat::ImpactCue;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;
	NetSecurityPolicy = EGameplayAbilityNetSecurityPolicy::ServerOnly;
}

const TSoftObjectPtr<UAnimMontage>& UTDMontageAbility::SelectMontage(const UTDCombatComponent& Source) const
{
	return Montage;
}

bool UTDMontageAbility::PrepareCast(const UTDCombatComponent& Source, FGameplayEventData& Data) const
{
	UAnimMontage* Selected = SelectMontage(Source).LoadSynchronous();
	if (!Selected || !Source.AbilityActorInfo.IsValid() || !Source.AbilityActorInfo->GetAnimInstance())
	{
		return false;
	}
	Data.OptionalObject = Selected;
	Data.EventMagnitude = bAttack ? 1.f + Source.GetStat(ETDStat::AttackSpeed) : 1.f;
	return true;
}

void UTDMontageAbility::ExecuteCast(UTDCombatComponent& Source, const FGameplayEventData* Event)
{
	// A server-initiated activation carries the exact variant, including empowered attacks.
	PlayingMontage = Event ? Cast<UAnimMontage>(const_cast<UObject*>(Event->OptionalObject.Get())) : nullptr;
	if (!PlayingMontage || Event->EventMagnitude <= 0.f)
	{
		OnInterrupted();
		return;
	}
	bImpacted = false;
	if (Source.IsOwnerActorAuthoritative())
	{
		Listen(TDAbilityEvent::Impact);
		Listen(TDAbilityEvent::RecoveryEnd);
		if (const FGameplayTag CueTag = SelectWindupCue(Source); CueTag.IsValid())
		{
			FGameplayCueParameters Cue;
			Cue.Location = Locked->GetOwner()->GetActorLocation();
			Cue.RawMagnitude = Event->EventMagnitude;
			Source.ExecuteGameplayCue(CueTag, Cue);
		}
	}

	// Recovery can release the cast lock before the follow-through has finished.
	UAbilityTask_PlayMontageAndWait* Play = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, PlayingMontage, Event->EventMagnitude, NAME_None, false);
	Play->OnCompleted.AddDynamic(this, &ThisClass::OnCompleted);
	Play->OnInterrupted.AddDynamic(this, &ThisClass::OnInterrupted);
	Play->OnCancelled.AddDynamic(this, &ThisClass::OnInterrupted);
	Play->ReadyForActivation();
}

void UTDMontageAbility::Listen(FGameplayTag Tag)
{
	UAbilityTask_WaitGameplayEvent* Wait = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, Tag, nullptr, false, true);
	Wait->EventReceived.AddDynamic(this, &ThisClass::OnTimingEvent);
	Wait->ReadyForActivation();
}

void UTDMontageAbility::OnTimingEvent(FGameplayEventData Payload)
{
	if (!IsActive() || Payload.OptionalObject.Get() != PlayingMontage || Payload.Instigator != GetAvatarActorFromActorInfo())
	{
		return;
	}
	if (Payload.EventTag == TDAbilityEvent::Impact && !bImpacted)
	{
		bImpacted = true;
		Contact();
	}
	else if (Payload.EventTag == TDAbilityEvent::RecoveryEnd)
	{
		Finish();
	}
}

void UTDMontageAbility::OnCompleted()
{
	// Missing recovery must never leave the cast locked. Never synthesize a missed hit.
	Finish();
}

void UTDMontageAbility::OnInterrupted()
{
	if (IsActive())
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, true);
	}
}

void UTDMontageAbility::EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayAbilityActivationInfo Activation, bool bReplicateEndAbility, bool bWasCancelled)
{
	PlayingMontage = nullptr;
	Super::EndAbility(Handle, Info, Activation, bReplicateEndAbility, bWasCancelled);
}
