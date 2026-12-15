#include "Hero/TDMasterYiAbilities.h"

#include "Abilities/Tasks/AbilityTask_Repeat.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Combat/TDCombatComponent.h"
#include "Combat/TDEffects.h"
#include "Engine/World.h"

namespace TDYi
{
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Alpha, "Ability.MasterYi.AlphaStrike");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Meditate, "Ability.MasterYi.Meditate");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Wuju, "Ability.MasterYi.WujuStyle");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Highlander, "Ability.MasterYi.Highlander");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Style, "Effect.MasterYi.WujuStyle");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Speed, "Effect.MasterYi.Highlander");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Guard, "Effect.Defense.Reduction.Meditate");

	void ShiftBuffs(UTDCombatComponent& Source, float Seconds)
	{
		for (FGameplayTag Tag : {Style.GetTag(), Speed.GetTag(), TDCombat::SlowImmune.GetTag()})
		{
			Source.ShiftTime(Tag, Seconds);
		}
	}
}

UTDGA_DoubleStrike::UTDGA_DoubleStrike()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
}

void UTDGA_DoubleStrike::OnGiveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(Info, Spec);
	if (Info->IsNetAuthority())
	{
		auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
		Source->OnAttackLanded.AddUObject(this, &ThisClass::OnAttack);
	}
}

void UTDGA_DoubleStrike::OnRemoveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec)
{
	if (Info->IsNetAuthority())
	{
		auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
		Source->OnAttackLanded.RemoveAll(this);
	}
	Super::OnRemoveAbility(Info, Spec);
}

void UTDGA_DoubleStrike::BuildStack()
{
	Stacks = FMath::Min(Stacks + 1, FMath::Max(0, AttacksRequired - 1));
}

void UTDGA_DoubleStrike::OnAttack(UTDCombatComponent& Target, bool bExtra)
{
	if (bExtra || ++Stacks < AttacksRequired)
	{
		return;
	}
	Stacks = 0;
	auto* Source = CastChecked<UTDCombatComponent>(GetAbilitySystemComponentFromActorInfo());
	Source->Strike(Target, TDCombat::BasicAttack, Source->GetStat(ETDStat::AttackDamage) * AttackRatio, true);
}

void UTDGA_YiChannel::ExecuteCast(UTDCombatComponent& Source, const FGameplayEventData* Event)
{
	if (Duration <= 0.f || Pulses < 1)
	{
		Finish();
		return;
	}
	PausedUntil = GetWorld()->GetTimeSeconds() + Duration;
	TDYi::ShiftBuffs(Source, Duration);
	// Repeat fires index zero synchronously. The last index closes the channel.
	auto* Task = UAbilityTask_Repeat::RepeatAction(this, Duration / Pulses, Pulses + 1);
	Task->OnPerformAction.AddDynamic(this, &ThisClass::Pulse);
	Task->ReadyForActivation();
}

void UTDGA_YiChannel::Pulse(int32 Index)
{
	auto* Source = Cast<UTDCombatComponent>(GetAbilitySystemComponentFromActorInfo());
	if (!IsActive() || !Source || !Source->IsAlive())
	{
		return;
	}
	OnPulse(*Source, Index);
	if (Index >= Pulses)
	{
		Finish();
	}
}

void UTDGA_YiChannel::EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayAbilityActivationInfo Activation, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (PausedUntil > 0.)
	{
		auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
		TDYi::ShiftBuffs(*Source, -FMath::Max(0., PausedUntil - GetWorld()->GetTimeSeconds()));
		PausedUntil = 0.;
		OnStop(*Source);
	}
	Super::EndAbility(Handle, Info, Activation, bReplicateEndAbility, bWasCancelled);
}

UTDGA_AlphaStrike::UTDGA_AlphaStrike()
{
	Slot = TEXT("Q");
	Id = TDYi::Alpha;
	ImpactCue = TDCombat::ImpactCue;
	ActivationOwnedTags.AddTag(TDCombat::Untargetable);
}

void UTDGA_AlphaStrike::OnGiveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(Info, Spec);
	if (Info->IsNetAuthority())
	{
		auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
		Source->OnAttackLanded.AddUObject(this, &ThisClass::ReduceOnAttack);
	}
}

void UTDGA_AlphaStrike::OnRemoveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec)
{
	if (Info->IsNetAuthority())
	{
		auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
		Source->OnAttackLanded.RemoveAll(this);
	}
	Super::OnRemoveAbility(Info, Spec);
}

void UTDGA_AlphaStrike::ReduceOnAttack(UTDCombatComponent& Target, bool bExtra)
{
	CastChecked<UTDCombatComponent>(GetAbilitySystemComponentFromActorInfo())->ReduceCooldown(Slot, 0.f, AttackCooldownReduction);
}

void UTDGA_AlphaStrike::OnPulse(UTDCombatComponent& Source, int32 Index)
{
	if (Index == 0)
	{
		return;
	}
	UTDCombatComponent* Next = InRange(Source, Locked.Get()) ? Locked.Get() : nullptr;
	for (const auto& Weak : Source.GetTargets())
	{
		if (Next && !Struck.Contains(Next))
		{
			break;
		}
		if (InRange(Source, Weak.Get()) && (!Next || !Struck.Contains(Weak)))
		{
			Next = Weak.Get();
		}
	}
	if (!Next)
	{
		return;
	}
	Source.Face(*Next);
	const float Scale = Struck.Contains(Next) ? RepeatRatio : 1.f;
	Struck.Add(Next);
	const float Power = Ranked(Damage) + Source.GetStat(ETDStat::AttackDamage) * AttackRatio;
	if (Hit(Source, *Next, Power * Scale, ETDDamageType::Physical, true).Landed() && Next->IsAlive())
	{
		Source.OnHitEffects.Broadcast(*Next, Scale * OnHitRatio);
	}
}

void UTDGA_AlphaStrike::OnStop(UTDCombatComponent& Source)
{
	Struck.Reset();
}

UTDGA_Meditate::UTDGA_Meditate()
{
	Slot = TEXT("W");
	Id = TDYi::Meditate;
	bSelf = true;
}

bool UTDGA_Meditate::AcceptAutoTarget(const UTDCombatComponent& Source, const UTDCombatComponent& Target) const
{
	const FTDVitals Vitals = Source.GetVitals();
	return Vitals.Health <= Vitals.MaxHealth * AutoHealthThreshold;
}

void UTDGA_Meditate::OnPulse(UTDCombatComponent& Source, int32 Index)
{
	if (Index == 0)
	{
		Source.RemoveEffects(TDYi::Guard, &Source);
		Guard = Source.ApplyStatus(Source, UTDGE_Duration::StaticClass(), TDYi::Guard, Duration, InitialReduction);
		if (InitialDuration <= 0.f)
		{
			EndInitialGuard();
		}
		else
		{
			auto* Wait = UAbilityTask_WaitDelay::WaitDelay(this, InitialDuration);
			Wait->OnFinish.AddDynamic(this, &ThisClass::EndInitialGuard);
			Wait->ReadyForActivation();
		}
		return;
	}
	const FTDVitals Vitals = Source.GetVitals();
	const float Missing = 1.f - Vitals.Health / Vitals.MaxHealth;
	Source.Heal((Ranked(Healing) + Source.GetStat(ETDStat::AbilityPower) * AbilityPowerRatio)
		* (1.f + Missing * MissingHealthBonus) / Pulses);
	if (PulsesPerStack > 0 && Index % PulsesPerStack == 0)
	{
		if (auto* Spec = Source.FindGranted(UTDGA_DoubleStrike::StaticClass()))
		{
			if (auto* Passive = Cast<UTDGA_DoubleStrike>(Spec->GetPrimaryInstance()))
			{
				Passive->BuildStack();
			}
		}
	}
}

void UTDGA_Meditate::EndInitialGuard()
{
	auto* Source = CastChecked<UTDCombatComponent>(GetAbilitySystemComponentFromActorInfo());
	Source->RemoveActiveGameplayEffect(Guard);
	Guard = Source->ApplyStatus(*Source, UTDGE_Duration::StaticClass(), TDYi::Guard, Duration, Ranked(Reduction));
}

void UTDGA_Meditate::OnStop(UTDCombatComponent& Source)
{
	Source.RemoveActiveGameplayEffect(Guard);
	if (Source.IsAlive() && LingeringDuration > 0.f)
	{
		Source.ApplyStatus(Source, UTDGE_Duration::StaticClass(), TDYi::Guard, LingeringDuration, Ranked(Reduction));
	}
}

UTDGA_WujuStyle::UTDGA_WujuStyle()
{
	Slot = TEXT("E");
	Id = TDYi::Wuju;
	bSelf = true;
}

void UTDGA_WujuStyle::OnGiveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(Info, Spec);
	if (Info->IsNetAuthority())
	{
		auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
		Source->OnHitEffects.AddUObject(this, &ThisClass::ApplyBonus);
	}
}

void UTDGA_WujuStyle::OnRemoveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec)
{
	if (Info->IsNetAuthority())
	{
		auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
		Source->OnHitEffects.RemoveAll(this);
	}
	Super::OnRemoveAbility(Info, Spec);
}

void UTDGA_WujuStyle::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	Source.ApplyStatus(Source, UTDGE_Duration::StaticClass(), TDYi::Style, Duration, Ranked(Damage));
}

void UTDGA_WujuStyle::ApplyBonus(UTDCombatComponent& Target, float Efficiency)
{
	auto* Source = CastChecked<UTDCombatComponent>(GetAbilitySystemComponentFromActorInfo());
	if (Source->HasStatus(TDYi::Style))
	{
		const float Extra = Source->EffectStrength(TDYi::Style) + Source->BonusAD() * BonusADRatio;
		Target.ApplyHit(Source->MakeHit(Extra * Efficiency, ETDDamageType::True, Id, ETDHitKind::Secondary));
	}
}

UTDGA_Highlander::UTDGA_Highlander()
{
	Slot = TEXT("R");
	Id = TDYi::Highlander;
	bSelf = true;
	bUltimate = true;
}

void UTDGA_Highlander::OnGiveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(Info, Spec);
	if (Info->IsNetAuthority())
	{
		auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
		Source->OnTakedown.AddUObject(this, &ThisClass::OnTakedown);
	}
}

void UTDGA_Highlander::OnRemoveAbility(const FGameplayAbilityActorInfo* Info, const FGameplayAbilitySpec& Spec)
{
	if (Info->IsNetAuthority())
	{
		auto* Source = CastChecked<UTDCombatComponent>(Info->AbilitySystemComponent.Get());
		Source->OnTakedown.RemoveAll(this);
	}
	Super::OnRemoveAbility(Info, Spec);
}

void UTDGA_Highlander::Impact(UTDCombatComponent& Source, TConstArrayView<UTDCombatComponent*> Targets)
{
	Source.RemoveEffects(TDCombat::Slow);
	Source.ApplyStatus(Source, UTDGE_Duration::StaticClass(), TDCombat::SlowImmune, Duration);
	Source.ApplyStatus(Source, UTDGE_AttackSpeed::StaticClass(), TDYi::Speed, Duration, Ranked(AttackSpeed));
}

void UTDGA_Highlander::OnTakedown(ETDUnitRank Rank)
{
	if (Rank == ETDUnitRank::Normal)
	{
		return;
	}
	auto* Source = CastChecked<UTDCombatComponent>(GetAbilitySystemComponentFromActorInfo());
	for (FName Name : RefundSlots)
	{
		Source->ReduceCooldown(Name, CooldownRefund);
	}
	if (Source->HasStatus(TDYi::Speed))
	{
		Source->ShiftTime(TDYi::Speed, Extension);
		Source->ShiftTime(TDCombat::SlowImmune, Extension);
	}
}
