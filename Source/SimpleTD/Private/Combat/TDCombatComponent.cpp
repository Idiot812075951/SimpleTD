#include "Combat/TDCombatComponent.h"

#include "Combat/TDAbility.h"
#include "Combat/TDAttributeSet.h"
#include "Combat/TDEffects.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UTDCombatComponent::UTDCombatComponent()
{
	SetIsReplicatedByDefault(true);
	SetReplicationMode(EGameplayEffectReplicationMode::Full);
}

void UTDCombatComponent::BeginPlay()
{
	Super::BeginPlay();
	InitAbilityActorInfo(GetOwner(), GetOwner());
	BindObservers();
}

void UTDCombatComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UTDCombatComponent, Rank);
	DOREPLIFETIME_CONDITION(UTDCombatComponent, AutomaticSlots, COND_OwnerOnly);
}

void UTDCombatComponent::BindObservers()
{
	if (bBound)
	{
		return;
	}
	bBound = true;
	GameplayEffectApplicationQueries.Add(FGameplayEffectApplicationQuery::CreateWeakLambda(this,
		[this](const FActiveGameplayEffectsContainer&, const FGameplayEffectSpec& Spec)
		{
			if (Spec.DynamicGrantedTags.HasTag(TDCombat::Slow) && HasStatus(TDCombat::SlowImmune))
			{
				return false;
			}
			return !Spec.GetDynamicAssetTags().HasTag(TDCombat::Debuff) ||
				(IsTargetable() && !HasStatus(TDCombat::DebuffImmune));
		}));
	OnActiveGameplayEffectAddedDelegateToSelf.AddWeakLambda(this,
		[this](UAbilitySystemComponent*, const FGameplayEffectSpec&, FActiveGameplayEffectHandle) { EffectsChanged(); });
	OnAnyGameplayEffectRemovedDelegate().AddWeakLambda(this, [this](const FActiveGameplayEffect&) { EffectsChanged(); });
	for (const FGameplayAttribute& Attribute : {UTDAttributeSet::GetHealthAttribute(), UTDAttributeSet::GetManaAttribute(),
		UTDAttributeSet::GetShieldAttribute(), UTDAttributeSet::GetMaxHealthAttribute(), UTDAttributeSet::GetMaxManaAttribute()})
	{
		GetGameplayAttributeValueChangeDelegate(Attribute).AddWeakLambda(this,
			[this](const FOnAttributeChangeData&) { OnVitalsChanged.Broadcast(GetVitals()); });
	}
}

void UTDCombatComponent::EffectsChanged()
{
	OnEffectsChanged.Broadcast();
}

bool UTDCombatComponent::CanWrite() const
{
	return IsValid(GetOwner()) && GetOwner()->HasAuthority() && GetWorld() && GetNetMode() != NM_Client;
}

bool UTDCombatComponent::InitializeCombat(const FTDBaseStats& Stats, ETDUnitRank InRank)
{
	if (!CanWrite() || bResolvingHit || Stats.FindRef(ETDStat::MaxHealth) <= 0.f)
	{
		return false;
	}
	for (const auto& Pair : Stats)
	{
		if (!FMath::IsFinite(Pair.Value) || Pair.Key >= ETDStat::Count)
		{
			return false;
		}
	}
	InitAbilityActorInfo(GetOwner(), GetOwner());
	InitStats(UTDAttributeSet::StaticClass(), nullptr);
	BindObservers();
	CancelAllAbilities();
	ClearAllAbilities();
	RemoveActiveEffects(FGameplayEffectQuery());
	AutomaticSlots.Reset();
	NextSlot = 0;
	Rank = InRank;
	StartingAD = Stats.FindRef(ETDStat::AttackDamage);
	Contributors.Reset();
	LaunchDuration = RegenElapsed = 0.f;
	for (uint8 Index = 0; Index < static_cast<uint8>(ETDStat::Count); ++Index)
	{
		const ETDStat Stat = static_cast<ETDStat>(Index);
		SetNumericAttributeBase(UTDAttributeSet::ForStat(Stat), Stats.FindRef(Stat));
	}
	SetNumericAttributeBase(UTDAttributeSet::GetShieldAttribute(), 0.f);
	SetNumericAttributeBase(UTDAttributeSet::GetHealthAttribute(), GetStat(ETDStat::MaxHealth));
	SetNumericAttributeBase(UTDAttributeSet::GetManaAttribute(), GetStat(ETDStat::MaxMana));
	PendingManual = NAME_None;
	OnReset.Broadcast();
	UpdateShouldTick();
	return true;
}

float UTDCombatComponent::GetStat(ETDStat Stat) const
{
	return Stat < ETDStat::Count ? GetNumericAttribute(UTDAttributeSet::ForStat(Stat)) : 0.f;
}

FTDVitals UTDCombatComponent::GetVitals() const
{
	FTDVitals Result;
	Result.Health = GetNumericAttribute(UTDAttributeSet::GetHealthAttribute());
	Result.Mana = GetNumericAttribute(UTDAttributeSet::GetManaAttribute());
	Result.Shield = GetNumericAttribute(UTDAttributeSet::GetShieldAttribute());
	Result.MaxHealth = GetStat(ETDStat::MaxHealth);
	Result.MaxMana = GetStat(ETDStat::MaxMana);
	return Result;
}

bool UTDCombatComponent::IsAlive() const
{
	return GetNumericAttribute(UTDAttributeSet::GetHealthAttribute()) > 0.f;
}

bool UTDCombatComponent::IncreaseBaseStat(ETDStat Stat, float Amount)
{
	if (!CanWrite() || !IsAlive() || Stat >= ETDStat::Count || !FMath::IsFinite(Amount) || Amount <= 0.f)
	{
		return false;
	}
	const FGameplayAttribute Attribute = UTDAttributeSet::ForStat(Stat);
	const float Updated = GetNumericAttributeBase(Attribute) + Amount;
	if (!FMath::IsFinite(Updated))
	{
		return false;
	}
	const FTDVitals Before = GetVitals();
	SetNumericAttributeBase(Attribute, Updated);
	if (Stat == ETDStat::MaxHealth)
	{
		SetNumericAttributeBase(UTDAttributeSet::GetHealthAttribute(), Before.Health + GetStat(Stat) - Before.MaxHealth);
	}
	else if (Stat == ETDStat::MaxMana)
	{
		SetNumericAttributeBase(UTDAttributeSet::GetManaAttribute(), Before.Mana + GetStat(Stat) - Before.MaxMana);
	}
	UpdateShouldTick();
	return true;
}

FTDHit UTDCombatComponent::MakeHit(float Power, ETDDamageType Type, FGameplayTag Ability, ETDHitKind Kind)
{
	FTDHit Hit;
	Hit.Source = this;
	Hit.Ability = Ability;
	Hit.Power = Power;
	Hit.Type = Type;
	Hit.Kind = Kind;
	const bool bPhysical = Type == ETDDamageType::Physical;
	Hit.PenPercent = GetStat(bPhysical ? ETDStat::ArmorPenPercent : ETDStat::MagicPenPercent);
	Hit.PenFlat = GetStat(bPhysical ? ETDStat::ArmorPenFlat : ETDStat::MagicPenFlat);
	return Hit;
}

namespace
{
	const FName DamageTypeKey(TEXT("Damage.Type"));
	const FName HitKindKey(TEXT("Damage.Kind"));
	const FName PenFlatKey(TEXT("Damage.PenFlat"));
	const FName PenPercentKey(TEXT("Damage.PenPercent"));
}

void UTDCombatComponent::ApplyDamageSpec(const FTDHit& Hit, TSubclassOf<UGameplayEffect> Effect, FGameplayTag Mark, int32 Stacks)
{
	UTDCombatComponent* Source = Hit.Source.Get();
	if (!CanWrite() || !IsAlive() || !Source || bResolvingHit || Stacks <= 0 || Hit.Power <= 0.f ||
		!FMath::IsFinite(Hit.Power) || Source->GetWorld() != GetWorld())
	{
		return;
	}
	FGameplayEffectContextHandle Context = Source->MakeEffectContext();
	Context.AddSourceObject(Source);
	const FGameplayEffectSpecHandle Spec = Source->MakeOutgoingSpec(Effect, 1.f, Context);
	if (!Spec.IsValid())
	{
		return;
	}
	if (Mark.IsValid())
	{
		Spec.Data->DynamicGrantedTags.AddTag(Mark);
		Spec.Data->AddDynamicAssetTag(TDCombat::Debuff);
	}
	if (Hit.Ability.IsValid() && !Mark.IsValid())
	{
		Spec.Data->AddDynamicAssetTag(Hit.Ability);
	}
	Spec.Data->SetStackCount(Stacks);
	Spec.Data->SetSetByCallerMagnitude(TDCombat::Power, Hit.Power);
	Spec.Data->SetSetByCallerMagnitude(DamageTypeKey, static_cast<float>(Hit.Type));
	Spec.Data->SetSetByCallerMagnitude(HitKindKey, static_cast<float>(Hit.Kind));
	Spec.Data->SetSetByCallerMagnitude(PenPercentKey, Hit.PenPercent);
	Spec.Data->SetSetByCallerMagnitude(PenFlatKey, Hit.PenFlat);
	Source->ApplyGameplayEffectSpecToTarget(*Spec.Data, this);
}

FTDDamageResult UTDCombatComponent::ApplyHit(const FTDHit& Hit)
{
	if (!CanWrite() || !IsAlive() || !Hit.Source.IsValid() || Hit.Power <= 0.f || bResolvingHit ||
		(Hit.Kind != ETDHitKind::Periodic && !IsTargetable()) ||
		(Hit.Kind == ETDHitKind::BasicAttack && BlockAttack.IsBound() && BlockAttack.Execute(Hit)))
	{
		return {};
	}
	// Capture only this execution. A nested on-hit proc may also change health or deliver the killing blow.
	FTDDamageResult Result;
	TGuardValue<FTDDamageResult*> Capture(DirectResult, &Result);
	ApplyDamageSpec(Hit, UTDGE_Damage::StaticClass(), {}, 1);
	return Result;
}

void UTDCombatComponent::ApplyPeriodic(const FTDHit& Hit, TSubclassOf<UGameplayEffect> Effect, FGameplayTag Mark, int32 Stacks)
{
	ApplyDamageSpec(Hit, Effect, Mark, Stacks);
}

void UTDCombatComponent::ResolveIncomingDamage(const FGameplayEffectSpec& Spec, float Amount)
{
	if (!CanWrite() || !IsAlive() || bResolvingHit)
	{
		return;
	}
	TGuardValue<bool> Guard(bResolvingHit, true);
	FTDHit Hit;
	Hit.Source = Cast<UTDCombatComponent>(Spec.GetContext().GetSourceObject());
	Hit.Ability = Spec.GetDynamicAssetTags().First();
	Hit.Power = Amount;
	Hit.Type = static_cast<ETDDamageType>(int32(Spec.GetSetByCallerMagnitude(DamageTypeKey, false, 0.f)));
	Hit.Kind = Spec.GetPeriod() > 0.f ? ETDHitKind::Periodic :
		static_cast<ETDHitKind>(int32(Spec.GetSetByCallerMagnitude(HitKindKey, false, 1.f)));
	if (Hit.Kind == ETDHitKind::Periodic ? HasStatus(TDCombat::DotImmune) : !IsTargetable())
	{
		return;
	}
	Hit.PenPercent = Spec.GetSetByCallerMagnitude(PenPercentKey, false, 0.f);
	Hit.PenFlat = Spec.GetSetByCallerMagnitude(PenFlatKey, false, 0.f);
	const ETDStat Resistance = Hit.Type == ETDDamageType::Physical ? ETDStat::Armor : ETDStat::MagicResist;
	const FTDVitals Before = GetVitals();
	const FTDDamageResult Result = TDCombat::ResolveDamage(Hit, GetStat(Resistance), Before, DamageReduction());
	if (!Result.Landed())
	{
		return;
	}
	if (DirectResult && Spec.GetPeriod() <= 0.f)
	{
		*DirectResult = Result;
	}
	SetNumericAttributeBase(UTDAttributeSet::GetShieldAttribute(), Before.Shield - Result.Absorbed);
	SetNumericAttributeBase(UTDAttributeSet::GetHealthAttribute(), Before.Health - Result.HealthLost);
	OnDamaged.Broadcast(Hit, Result);
	if (UTDCombatComponent* Source = Hit.Source.Get(); Source && Source != this)
	{
		Contributors.Add(Source);
		const float Steal = Hit.Kind == ETDHitKind::BasicAttack ? Source->GetStat(ETDStat::LifeSteal) : 0.f;
		Source->Heal(Result.HealthLost * (Steal + Source->GetStat(ETDStat::Omnivamp)));
		if (Hit.Kind == ETDHitKind::BasicAttack || Hit.Kind == ETDHitKind::Skill)
		{
			TGuardValue<bool> AllowSecondary(bResolvingHit, false);
			Source->OnDirectHit.Broadcast(*this, Hit, Result);
		}
	}
	if (Result.bKilled)
	{
		for (const auto& Contributor : Contributors)
		{
			if (Contributor.IsValid() && Contributor->IsAlive())
			{
				Contributor->OnTakedown.Broadcast(Rank);
			}
		}
		Contributors.Reset();
		PendingManual = NAME_None;
		OnDeath.Broadcast(Hit, Result);
		CancelAllAbilities();
		ClearAllAbilities();
		RemoveActiveEffects(FGameplayEffectQuery());
		AutomaticSlots.Reset();
		UpdateShouldTick();
	}
}

float UTDCombatComponent::Heal(float Amount)
{
	if (!CanWrite() || !IsAlive() || !FMath::IsFinite(Amount) || Amount <= 0.f)
	{
		return 0.f;
	}
	const FTDVitals Before = GetVitals();
	const float Actual = FMath::Min(Amount * (1.f + GetStat(ETDStat::HealShieldPower)), Before.MaxHealth - Before.Health);
	if (Actual <= 0.f)
	{
		return 0.f;
	}
	FGameplayEffectSpecHandle Spec = MakeOutgoingSpec(UTDGE_Heal::StaticClass(), 1.f, MakeEffectContext());
	Spec.Data->SetSetByCallerMagnitude(TDCombat::Healing, Actual);
	ApplyGameplayEffectSpecToSelf(*Spec.Data);
	return FMath::Max(0.f, GetVitals().Health - Before.Health);
}

float UTDCombatComponent::AddShield(float Amount)
{
	if (!CanWrite() || !IsAlive() || !FMath::IsFinite(Amount) || Amount <= 0.f)
	{
		return 0.f;
	}
	Amount *= 1.f + GetStat(ETDStat::HealShieldPower);
	ApplyModToAttribute(UTDAttributeSet::GetShieldAttribute(), EGameplayModOp::Additive, Amount);
	return Amount;
}

FActiveGameplayEffectHandle UTDCombatComponent::ApplyStatus(UTDCombatComponent& Source,
	TSubclassOf<UGameplayEffect> Effect, FGameplayTag Tag, float Duration, float Strength)
{
	if (!CanWrite() || !IsAlive() || !Effect || !Tag.IsValid())
	{
		return {};
	}
	FGameplayEffectContextHandle Context = Source.MakeEffectContext();
	Context.AddSourceObject(&Source);
	const FGameplayEffectSpecHandle Spec = Source.MakeOutgoingSpec(Effect, 1.f, Context);
	Spec.Data->DynamicGrantedTags.AddTag(Tag);
	Spec.Data->SetSetByCallerMagnitude(TDCombat::Strength, Strength);
	if (this != &Source || Tag == TDCombat::Slow || Tag.MatchesTag(TDCombat::Stun) || Tag == TDCombat::Airborne)
	{
		Spec.Data->AddDynamicAssetTag(TDCombat::Debuff);
	}
	if (Duration > 0.f)
	{
		Spec.Data->SetDuration(Duration, true);
	}
	return Source.ApplyGameplayEffectSpecToTarget(*Spec.Data, this);
}

bool UTDCombatComponent::Stagger(UTDCombatComponent& Source, float Duration, bool bAirborne)
{
	const float Seconds = bAirborne ? Duration : Duration * (1.f - GetStat(ETDStat::Tenacity));
	if (bAirborne && HasStatus(TDCombat::DisplacementImmune))
	{
		return false;
	}
	return ApplyControl(Source, bAirborne ? TDCombat::Airborne : TDCombat::Stun, Seconds);
}

bool UTDCombatComponent::KnockDown(UTDCombatComponent& Source, float RecoverySeconds, float Distance, float Height, float FlightSeconds)
{
	// Knockdown uses a fixed flight followed by a separate get-up phase. A regular stun still scales with tenacity.
	const float Flight = HasStatus(TDCombat::DisplacementImmune) ? 0.f : FMath::Max(0.f, FlightSeconds);
	if (!ApplyControl(Source, TDCombat::Knockdown, Flight + FMath::Max(0.f, RecoverySeconds), Flight))
	{
		return false;
	}
	if (Flight > 0.f)
	{
		ApplyStatus(Source, UTDGE_Duration::StaticClass(), TDCombat::Airborne, Flight);
		const FVector Start = GetOwner()->GetActorLocation();
		const FVector Away = (Start - Source.GetOwner()->GetActorLocation()).GetSafeNormal2D(UE_SMALL_NUMBER, Source.GetOwner()->GetActorForwardVector());
		LaunchTo(Start + Away * FMath::Max(0.f, Distance), Flight, Height);
	}
	return true;
}

bool UTDCombatComponent::ApplyControl(UTDCombatComponent& Source, FGameplayTag Tag, float Seconds, float FlightSeconds)
{
	if (HasStatus(TDCombat::ControlImmune) || Seconds <= 0.f ||
		!ApplyStatus(Source, UTDGE_Stagger::StaticClass(), Tag, Seconds, FlightSeconds).IsValid())
	{
		return false;
	}
	const FGameplayTagContainer Actions(TDCombat::Action);
	CancelAbilities(&Actions);
	OnInterrupted.Broadcast();
	return true;
}

int32 UTDCombatComponent::GetStacks(FGameplayTag Id, const UTDCombatComponent* Source) const
{
	int32 Count = 0;
	for (const FActiveGameplayEffectHandle Handle : GetActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAllOwningTags(FGameplayTagContainer(Id))))
	{
		const FActiveGameplayEffect* Effect = GetActiveGameplayEffect(Handle);
		if (Effect && (!Source || Effect->Spec.GetContext().GetSourceObject() == Source))
		{
			Count += Effect->Spec.GetStackCount();
		}
	}
	return Count;
}

int32 UTDCombatComponent::RemoveEffects(FGameplayTag Id, const UTDCombatComponent* Source)
{
	if (!CanWrite())
	{
		return 0;
	}
	int32 Removed = 0;
	for (const FActiveGameplayEffectHandle Handle : GetActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAllOwningTags(FGameplayTagContainer(Id))))
	{
		const FActiveGameplayEffect* Effect = GetActiveGameplayEffect(Handle);
		if (Effect && (!Source || Effect->Spec.GetContext().GetSourceObject() == Source))
		{
			Removed += RemoveActiveGameplayEffect(Handle) ? 1 : 0;
		}
	}
	return Removed;
}

TPair<float, float> UTDCombatComponent::Clock(FGameplayTag Id) const
{
	TPair<float, float> Result(0.f, 0.f);
	if (Id.IsValid())
	{
		const auto Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Id));
		for (const auto& Time : GetActiveEffectsTimeRemainingAndDuration(Query))
		{
			if (Time.Key > Result.Key)
			{
				Result = Time;
			}
		}
	}
	return Result;
}

const UTDAbility* UTDCombatComponent::FindSlot(FName Slot) const
{
	for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		const UTDAbility* Ability = Cast<UTDAbility>(Spec.Ability);
		if (Ability && Ability->Slot == Slot)
		{
			return Ability;
		}
	}
	return nullptr;
}

float UTDCombatComponent::Cooldown(FName Slot) const
{
	const UTDAbility* Ability = FindSlot(Slot);
	return Ability ? Clock(Ability->Id).Key : 0.f;
}

bool UTDCombatComponent::Grant(TSubclassOf<UGameplayAbility> Class, bool bAuto, int32 Level)
{
	if (!CanWrite() || !Class || Level < 1 || !IsAlive())
	{
		return false;
	}
	const UTDAbility* Ability = Cast<UTDAbility>(Class.GetDefaultObject());
	if (FindAbilitySpecFromClass(Class) || (Ability && (Ability->Slot.IsNone() || FindSlot(Ability->Slot))))
	{
		return false;
	}
	const FGameplayAbilitySpecHandle Handle = GiveAbility(FGameplayAbilitySpec(Class, Level));
	if (!Handle.IsValid())
	{
		return false;
	}
	if (Ability)
	{
		SetAutomatic(Ability->Slot, bAuto);
	}
	return true;
}

bool UTDCombatComponent::TryStart(FName Slot, UTDCombatComponent* Selected)
{
	const UTDAbility* Ability = FindSlot(Slot);
	if (!CanWrite() || !Ability || (Selected && !Targets.Contains(Selected)))
	{
		return false;
	}
	const FGameplayAbilitySpec* Spec = FindAbilitySpecFromClass(Ability->GetClass());
	if (!Spec)
	{
		return false;
	}
	if (Spec->IsActive() && Ability->CanCancelWithInput())
	{
		CancelAbilityHandle(Spec->Handle);
		return true;
	}
	TGuardValue<TWeakObjectPtr<UTDCombatComponent>> Guard(RequestedTarget, Selected);
	FGameplayEventData CastData;
	CastData.Instigator = GetOwner();
	CastData.EventTag = Ability->Id;
	if (!Ability->PrepareCast(*this, CastData))
	{
		return false;
	}
	// GAS forwards the cast snapshot to the owning client for ServerInitiated abilities.
	return TriggerAbilityFromGameplayEvent(Spec->Handle, AbilityActorInfo.Get(), Ability->Id, &CastData, *this);
}

void UTDCombatComponent::OnRemoveAbility(FGameplayAbilitySpec& Spec)
{
	const UTDAbility* Ability = Cast<UTDAbility>(Spec.Ability);
	if (CanWrite() && Ability && AutomaticSlots.Remove(Ability->Slot) > 0)
	{
		OnRep_AutomaticSlots();
		UpdateShouldTick();
	}
	Super::OnRemoveAbility(Spec);
}

void UTDCombatComponent::SetAutomatic(FName Slot, bool bEnabled)
{
	const UTDAbility* Ability = FindSlot(Slot);
	if (!CanWrite() || !Ability || IsAutomatic(Slot) == bEnabled)
	{
		return;
	}
	if (bEnabled)
	{
		AutomaticSlots.Add(Slot);
	}
	else
	{
		AutomaticSlots.Remove(Slot);
	}
	OnRep_AutomaticSlots();
	UpdateShouldTick();
}

void UTDCombatComponent::OnRep_AutomaticSlots()
{
	OnAutomationChanged.Broadcast();
}

void UTDCombatComponent::Track(UTDCombatComponent* Unit)
{
	if (IsValid(Unit) && Unit != this && Unit->GetWorld() == GetWorld() && !Targets.Contains(Unit))
	{
		Targets.RemoveAll([](const auto& Tracked) { return !Tracked.IsValid(); });
		Targets.Add(Unit);
		OnTargetAdded.Broadcast(Unit);
	}
}

void UTDCombatComponent::RequestManual(FName Slot)
{
	const UTDAbility* Ability = FindSlot(Slot);
	if (!CanWrite() || !IsAlive() || !Ability)
	{
		return;
	}
	const FGameplayAbilitySpec* Spec = FindAbilitySpecFromClass(Ability->GetClass());
	if (!Spec)
	{
		return;
	}
	// A second press on a cancellable channel must not wait for that channel to end.
	if (Spec->IsActive() && Ability->CanCancelWithInput())
	{
		PendingManual = NAME_None;
		CancelAbilityHandle(Spec->Handle);
		OnManualResult.Broadcast(Slot, ETDInputResult::Cancelled);
		return;
	}
	if (HasStatus(Ability->Id))
	{
		OnManualResult.Broadcast(Slot, ETDInputResult::Cooldown);
		return;
	}
	// Buffer only the latest ready input. Reacquire the target at execution, never hold a stale actor.
	PendingManual = NAME_None;
	if (IsBusy())
	{
		PendingManual = Slot;
		ManualUntil = GetWorld()->GetTimeSeconds() + 1.5;
		UpdateShouldTick();
		OnManualResult.Broadcast(Slot, ETDInputResult::Queued);
		return;
	}
	ResolveManual(Slot);
}

void UTDCombatComponent::ResolveManual(FName Slot)
{
	const UTDAbility* Ability = FindSlot(Slot);
	const auto* Spec = Ability ? FindAbilitySpecFromClass(Ability->GetClass()) : nullptr;
	ETDInputResult Result = ETDInputResult::Blocked;
	if (Spec && !HasStatus(Ability->IsBasicAttack() ? TDCombat::BlockAttacks : TDCombat::BlockAbilities))
	{
		if (HasStatus(Ability->Id))
		{
			Result = ETDInputResult::Cooldown;
		}
		else if (GetVitals().Mana < Ability->CostAt(Spec->Level))
		{
			Result = ETDInputResult::Mana;
		}
		else
		{
			Result = TryStart(Slot) ? ETDInputResult::Activated : ETDInputResult::NoTarget;
		}
	}
	OnManualResult.Broadcast(Slot, Result);
}

void UTDCombatComponent::ChooseAutomatic()
{
	if (Targets.IsEmpty() || IsBusy())
	{
		return;
	}
	// Round-robin among eligible specs. Target selection belongs to each ability.
	for (int32 I = 0; I < AutomaticSlots.Num(); ++I)
	{
		NextSlot %= AutomaticSlots.Num();
		const FName Slot = AutomaticSlots[NextSlot++];
		const UTDAbility* Ability = FindSlot(Slot);
		if (Ability && !HasStatus(Ability->Id))
		{
			UTDCombatComponent* Unit = Ability->SelectAutomaticTarget(*this);
			if (Unit && TryStart(Slot, Unit))
			{
				return;
			}
		}
	}
}

void UTDCombatComponent::LaunchTo(FVector End, float Seconds, float Height)
{
	if (!CanWrite() || Seconds <= 0.f)
	{
		return;
	}
	// When a second displacement replaces the first, don't treat midair Z as the ground.
	if (LaunchDuration > 0.f)
	{
		End.Z = LaunchEnd.Z;
	}
	LaunchHeight = FMath::Max(0.f, Height);
	LaunchStart = GetOwner()->GetActorLocation();
	LaunchEnd = End;
	LaunchTime = GetWorld()->GetTimeSeconds();
	LaunchDuration = Seconds;
	GetOwner()->ForceNetUpdate();
	UpdateShouldTick();
}

bool UTDCombatComponent::GetShouldTick() const
{
	return Super::GetShouldTick() || (CanWrite() && (!PendingManual.IsNone() || !AutomaticSlots.IsEmpty() || LaunchDuration > 0.f ||
		GetStat(ETDStat::HealthRegen) > 0.f || GetStat(ETDStat::ManaRegen) > 0.f));
}

void UTDCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTick)
{
	Super::TickComponent(DeltaTime, TickType, ThisTick);
	if (!CanWrite() || !IsAlive())
	{
		return;
	}
	if (LaunchDuration > 0.f)
	{
		const double T = FMath::Clamp((GetWorld()->GetTimeSeconds() - LaunchTime) / LaunchDuration, 0., 1.);
		const FVector Arc = FVector::UpVector * (LaunchHeight * 4. * T * (1. - T));
		GetOwner()->SetActorLocation(FMath::Lerp(LaunchStart, LaunchEnd, T * (2. - T)) + Arc);
		if (T >= 1.)
		{
			LaunchDuration = 0.f;
			GetOwner()->ForceNetUpdate();
			UpdateShouldTick();
		}
	}
	RegenElapsed += DeltaTime;
	const int32 Seconds = FMath::FloorToInt(RegenElapsed);
	if (Seconds > 0)
	{
		RegenElapsed -= Seconds;
		Heal(GetStat(ETDStat::HealthRegen) * Seconds / 5.f);
		if (GetStat(ETDStat::ManaRegen) > 0.f)
		{
			ApplyModToAttribute(UTDAttributeSet::GetManaAttribute(), EGameplayModOp::Additive,
				GetStat(ETDStat::ManaRegen) * Seconds / 5.f);
		}
	}
	if (!PendingManual.IsNone())
	{
		const bool bExpired = GetWorld()->GetTimeSeconds() > ManualUntil;
		if (!bExpired && IsBusy())
		{
			return;
		}
		const FName Slot = PendingManual;
		PendingManual = NAME_None;
		if (bExpired)
		{
			OnManualResult.Broadcast(Slot, ETDInputResult::Expired);
		}
		else
		{
			ResolveManual(Slot);
		}
		UpdateShouldTick();
		return;
	}
	if (!AutomaticSlots.IsEmpty())
	{
		ChooseAutomatic();
	}
}

void UTDCombatComponent::Face(const UTDCombatComponent& Target)
{
	const FVector Direction = (Target.GetOwner()->GetActorLocation() - GetOwner()->GetActorLocation()).GetSafeNormal2D();
	if (!Direction.IsNearlyZero() && !Direction.Equals(GetOwner()->GetActorForwardVector(), UE_KINDA_SMALL_NUMBER))
	{
		GetOwner()->SetActorRotation(Direction.Rotation());
		GetOwner()->ForceNetUpdate();
	}
}

bool UTDCombatComponent::InCone(const UTDCombatComponent& Target, float Degrees, bool bRear) const
{
	const FVector Delta = Target.GetOwner()->GetActorLocation() - GetOwner()->GetActorLocation();
	const FVector Axis = bRear ? -GetOwner()->GetActorForwardVector() : GetOwner()->GetActorForwardVector();
	return Degrees >= 360.f || FVector::DotProduct(Axis, Delta.GetSafeNormal2D()) >=
		FMath::Cos(FMath::DegreesToRadians(Degrees * .5)) - UE_KINDA_SMALL_NUMBER;
}

float UTDCombatComponent::RollCritical(float Power) const
{
	const float Chance = GetStat(ETDStat::CritChance);
	return Chance >= 1.f || (Chance > 0.f && FMath::FRand() < Chance) ?
		Power * FMath::Max(1.f, GetStat(ETDStat::CritDamage)) : Power;
}

FTDDamageResult UTDCombatComponent::Strike(UTDCombatComponent& Target, FGameplayTag Id, float Damage, bool bExtra)
{
	if (!CanWrite() || !IsAlive() || HasStatus(TDCombat::BlockAttacks))
	{
		return {};
	}
	const auto Result = ResolveStrike(Target, MakeHit(RollCritical(Damage), ETDDamageType::Physical, Id, ETDHitKind::BasicAttack));
	if (Result.Landed())
	{
		OnAttackLanded.Broadcast(Target, bExtra);
	}
	return Result;
}

FTDDamageResult UTDCombatComponent::ResolveStrike(UTDCombatComponent& Target, const FTDHit& Hit)
{
	const auto Result = Target.ApplyHit(Hit);
	if (Result.Landed() && Target.IsAlive())
	{
		OnHitEffects.Broadcast(Target, 1.f);
	}
	return Result;
}

void UTDCombatComponent::StrikeGroup(TConstArrayView<UTDCombatComponent*> Victims, FGameplayTag Id, float Damage)
{
	if (!CanWrite() || !IsAlive() || Victims.IsEmpty() || HasStatus(TDCombat::BlockAttacks))
	{
		return;
	}
	const FTDHit Hit = MakeHit(RollCritical(Damage), ETDDamageType::Physical, Id, ETDHitKind::BasicAttack);
	UTDCombatComponent* First = nullptr;
	for (auto* Victim : Victims)
	{
		if (IsValid(Victim) && ResolveStrike(*Victim, Hit).Landed() && !First)
		{
			First = Victim;
		}
	}
	if (First)
	{
		OnAttackLanded.Broadcast(*First, false);
	}
}

FGameplayAbilitySpec* UTDCombatComponent::FindGranted(TSubclassOf<UGameplayAbility> Parent) const
{
	for (const auto& Spec : GetActivatableAbilities())
	{
		if (Spec.Ability && Spec.Ability->IsA(Parent))
		{
			return FindAbilitySpecFromHandle(Spec.Handle);
		}
	}
	return nullptr;
}

float UTDCombatComponent::EffectStrength(FGameplayTag Tag) const
{
	for (auto Handle : GetActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAllOwningTags(FGameplayTagContainer(Tag))))
	{
		if (const auto* Active = GetActiveGameplayEffect(Handle))
		{
			return Active->Spec.GetSetByCallerMagnitude(TDCombat::Strength, false, 0.f);
		}
	}
	return 0.f;
}

float UTDCombatComponent::DamageReduction() const
{
	if (!HasStatus(TDCombat::Reduction))
	{
		return 0.f;
	}
	float Remaining = 1.f;
	for (auto Handle : GetActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAllOwningTags(FGameplayTagContainer(TDCombat::Reduction))))
	{
		if (const auto* Active = GetActiveGameplayEffect(Handle))
		{
			Remaining *= 1.f - Active->Spec.GetSetByCallerMagnitude(TDCombat::Strength, false, 0.f);
		}
	}
	return 1.f - Remaining;
}

void UTDCombatComponent::ShiftTime(FGameplayTag Tag, float Seconds)
{
	if (!CanWrite() || !FMath::IsFinite(Seconds) || FMath::IsNearlyZero(Seconds))
	{
		return;
	}
	for (auto Handle : GetActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAllOwningTags(FGameplayTagContainer(Tag))))
	{
		const auto* Active = GetActiveGameplayEffect(Handle);
		if (!Active || Active->Spec.GetDuration() <= 0.f)
		{
			continue;
		}
		if (Active->GetTimeRemaining(GetWorld()->GetTimeSeconds()) + Seconds <= 0.f)
		{
			RemoveActiveGameplayEffect(Handle);
		}
		else
		{
			ModifyActiveEffectStartTime(Handle, Seconds);
		}
	}
	EffectsChanged();
}

void UTDCombatComponent::ReduceCooldown(FName Slot, float Fraction, float Seconds)
{
	if (const UTDAbility* Ability = FindSlot(Slot))
	{
		ShiftTime(Ability->Id, -FMath::Max(0.f, Cooldown(Slot) * FMath::Clamp(Fraction, 0.f, 1.f) + Seconds));
	}
}
