#include "Hero/TDSinevaAnimInstance.h"

#include "Animation/AnimSequence.h"
#include "Combat/TDCombatComponent.h"
#include "GameFramework/Actor.h"
#include "Hero/TDHeroSkills.h"
#include "Hero/TDSinevaAbilities.h"

void UTDSinevaAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	Combat = GetOwningActor() ? GetOwningActor()->FindComponentByClass<UTDCombatComponent>() : nullptr;
	if (Combat.IsValid())
	{
		Combat->OnCue.RemoveAll(this);
		Combat->OnCue.AddUObject(this, &ThisClass::PlayCue);
	}
	bArmored = Combat.IsValid() && Combat->HasStatus(TDSineva::Armored);
	Pending.Reset();
	ReturnToStance();
	StanceSequence = DisplaySequence;
	DisplayWeight = 0.f;
}

void UTDSinevaAnimInstance::NativeUninitializeAnimation()
{
	if (Combat.IsValid())
	{
		Combat->OnCue.RemoveAll(this);
		Combat.Reset();
	}
	Super::NativeUninitializeAnimation();
}

void UTDSinevaAnimInstance::Show(FName Name, float Rate, float Start)
{
	Motion = Name;
	DisplaySequence = Motions.FindRef(Name);
	DisplaySeconds = Start;
	Speed = Rate;
}

bool UTDSinevaAnimInstance::IsResting() const
{
	return Motion == TEXT("Idle") || Motion == TEXT("X_Hold");
}

void UTDSinevaAnimInstance::Queue(FName Name, float Rate)
{
	if (IsResting())
	{
		Show(Name, Rate);
	}
	else
	{
		Pending.Add({Name, Rate});
	}
}

void UTDSinevaAnimInstance::ReturnToStance()
{
	if (!Pending.IsEmpty())
	{
		const FReaction Next = Pending[0];
		Pending.RemoveAt(0, 1, EAllowShrinking::No);
		Show(Next.Clip, Next.Rate);
		return;
	}
	Show(bArmored ? TEXT("X_Hold") : TEXT("Idle"), 1.f);
}

void UTDSinevaAnimInstance::UpdateStance()
{
	const bool bNow = Combat.IsValid() && Combat->HasStatus(TDSineva::Armored);
	if (bNow != bArmored)
	{
		bArmored = bNow;
		Pending.Reset();
		StanceSequence = Motions.FindRef(bArmored ? TEXT("X_Hold") : TEXT("Idle"));
		DisplayWeight = 1.f;
		Show(bArmored ? TEXT("X_On") : TEXT("X_Off"), 2.5f);
	}
}

void UTDSinevaAnimInstance::PlayCue(const FGameplayCueParameters& Cue)
{
	UpdateStance();
	const FGameplayTag Tag = Cue.OriginalTag;
	if (Tag == TDSineva::Block || Tag == TDSineva::RearBlock)
	{
		// Repeated hits must not rewind an active skill.
		if (IsResting())
		{
			Show(Tag == TDSineva::Block ? TEXT("X_Block") : TEXT("RearBlock"), 1.6f);
		}
		return;
	}
	if (Tag == TDSineva::GrappleBashCue && bArmored && Cue.RawMagnitude > 0.f)
	{
		// Both clips have the same opening. Extend the live or buffered pull without replaying it.
		if (Motion == TEXT("X_V"))
		{
			Show(TEXT("X_V_Bash_Attack"), 2.3f, FMath::Min(DisplaySeconds, 31.f / 24.f));
			return;
		}
		for (FReaction& Reaction : Pending)
		{
			if (Reaction.Clip == TEXT("X_V"))
			{
				Reaction.Clip = TEXT("X_V_Bash_Attack");
				return;
			}
		}
	}

	// Only buffer a short burst. Never accumulate stale actions under high attack speed.
	if (Pending.Num() >= 3)
	{
		return;
	}
	if (Tag == TDKit::CueQ)
	{
		Queue(bArmored ? TEXT("X_G") : TEXT("G"), 2.6f);
	}
	else if (Tag == TDKit::CueW)
	{
		const float Pull = (bArmored ? 31.f : 38.f) / 24.f;
		Queue(bArmored ? TEXT("X_V") : TEXT("V"), Pull / FMath::Max(Cue.RawMagnitude, .1f));
	}
	else if (Tag == TDSineva::BashCue || Tag == TDSineva::CounterCue || Tag == TDSineva::GrappleBashCue)
	{
		const bool bFollowUp = Cue.RawMagnitude > 0.f;
		if (bFollowUp && Tag == TDSineva::CounterCue)
		{
			if (Motion == TEXT("X_Block"))
			{
				Show(TEXT("X_Block_Bash_Attack"), 2.4f, DisplaySeconds);
			}
			else
			{
				Queue(TEXT("X_Block_Bash_Attack"), 2.4f);
			}
			return;
		}
		if (!bArmored)
		{
			Queue(TEXT("X_On"), 3.5f);
		}
		Queue(bFollowUp ? TEXT("X_Bash_Attack") : TEXT("X_Bash"), 2.3f);
		if (!bArmored)
		{
			Queue(TEXT("X_Off"), 3.5f);
		}
	}
}

void UTDSinevaAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	UpdateStance();
	if (!DisplaySequence)
	{
		DisplayWeight = 0.f;
		return;
	}
	if (!IsResting())
	{
		// Auto-cast can issue consecutive skills on adjacent ticks. Compress their transitions only.
		const bool bCatchUp = !Pending.IsEmpty() && Pending[0].Clip != TEXT("X_Off");
		DisplaySeconds += DeltaSeconds * (bCatchUp ? FMath::Max(Speed, 4.5f) : Speed);
		if (DisplaySeconds >= DisplaySequence->GetPlayLength())
		{
			ReturnToStance();
		}
	}
	// Only blend the pose. The GAS montage keeps its own server-side timing and notifications.
	DisplayWeight = FMath::FInterpConstantTo(DisplayWeight, IsResting() ? 0.f : 1.f, DeltaSeconds, 12.f);
}
