#include "UI/TDRunPanel.h"

#include "Combat/TDCombatComponent.h"
#include "Debug/TDDariusFigure.h"
#include "Defense/TDCubeEnemy.h"
#include "Defense/TDDefenseController.h"
#include "UI/TDHeroSelectPanel.h"
#include "Defense/TDMonsterMesh.h"
#include "Defense/TDSinevaFX.h"
#include "Defense/TDDefenseTower.h"
#include "EngineUtils.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SViewport.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "Combat/TDAbility.h"
#include "Engine/Texture2D.h"
#include "Hero/TDGA_Sweep.h"
#include "TimerManager.h"

void ATDDefenseHUD::BeginPlay()
{
	Super::BeginPlay();
	// Local presentation also covers enemies already present when a client joins.
	for (TActorIterator<ATDCubeEnemy> It(GetWorld()); It; ++It)
	{
		UTDMonsterMesh::Install(**It);
	}
	for (TActorIterator<ATDDefenseTower> It(GetWorld()); It; ++It)
	{
		UTDSinevaFX::Install(**It);
	}
	EnemySpawned = GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda([](AActor* Actor)
	{
		if (ATDCubeEnemy* Enemy = Cast<ATDCubeEnemy>(Actor))
		{
			UTDMonsterMesh::Install(*Enemy);
		}
		else if (ATDDefenseTower* Tower = Cast<ATDDefenseTower>(Actor))
		{
			UTDSinevaFX::Install(*Tower);
		}
	}));
	if (ATDDefenseController* PC = Cast<ATDDefenseController>(GetOwningPlayerController()))
	{
		PC->OnSelectionChanged.AddUObject(this, &ThisClass::AttachPanel);
		PC->OnPossessedPawnChanged.AddDynamic(this, &ThisClass::PawnChanged);
	}
	AttachPanel();
}

void ATDDefenseHUD::PawnChanged(APawn* Previous, APawn* Current)
{
	if (Panel && Previous != Current)
	{
		Panel->RemoveFromParent();
		Panel = nullptr;
	}
	AttachPanel();
}

void ATDDefenseHUD::AttachPanel()
{
	ATDDefenseController* PC = Cast<ATDDefenseController>(GetOwningPlayerController());
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!PC || !Viewport || !Viewport->GetGameViewportWidget().IsValid() || Panel)
	{
		return;
	}
	ATDDefenseTower* Tower = Cast<ATDDefenseTower>(PC->GetPawn());
	if (!Tower)
	{
		if (!Selection && PC->IsChoosingHero())
		{
			UClass* Layout = LoadClass<UTDHeroSelectPanel>(nullptr, TEXT("/Game/UI/WBP_HeroSelect.WBP_HeroSelect_C"));
			if (ensure(Layout))
			{
				Selection = CreateWidget<UTDHeroSelectPanel>(PC, Layout);
				Selection->AddToViewport();
				PC->SetShowMouseCursor(true);
				PC->SetInputMode(FInputModeUIOnly().SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
			}
		}
		return;
	}
	if (!Tower->HasActorBegunPlay())
	{
		GetWorldTimerManager().ClearTimer(WaitForPawn);
		WaitForPawn = GetWorldTimerManager().SetTimerForNextTick(this, &ATDDefenseHUD::AttachPanel);
		return;
	}
	if (Selection)
	{
		Selection->RemoveFromParent();
		Selection = nullptr;
	}
	if (Tower->HasSkill(UTDGA_Sweep::StaticClass()))
	{
		ATDDariusFigure::Install(*Tower->GetCombat());
	}
	UClass* Layout = LoadClass<UTDRunPanel>(nullptr, TEXT("/Game/UI/WBP_GASPanel.WBP_GASPanel_C"));
	if (Layout)
	{
		Panel = CreateWidget<UTDRunPanel>(PC, Layout);
		Panel->AddToViewport();
		Panel->Observe(*Tower);
		PC->SetShowMouseCursor(true);
		PC->SetInputMode(FInputModeGameAndUI().SetWidgetToFocus(Viewport->GetGameViewportWidget())
			.SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
	}
}

void ATDDefenseHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	if (ATDDefenseController* PC = Cast<ATDDefenseController>(GetOwningPlayerController()))
	{
		PC->OnSelectionChanged.RemoveAll(this);
		PC->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::PawnChanged);
	}
	if (Selection)
	{
		Selection->RemoveFromParent();
	}
	GetWorld()->RemoveOnActorSpawnedHandler(EnemySpawned);
	GetWorldTimerManager().ClearTimer(WaitForPawn);
	if (Panel)
	{
		Panel->RemoveFromParent();
	}
	Super::EndPlay(Reason);
}

void UTDRunPanel::Observe(ATDDefenseTower& InTower)
{
	Tower = &InTower;
	RefreshIdentity();
	InTower.OnRunChanged.AddWeakLambda(this, [this]()
	{
		RefreshStats();
		RefreshVitals();
		RefreshIdentity();
		if (InspectedIndex != INDEX_NONE)
		{
			RefreshTip();
		}
	});
	InTower.GetCombat()->OnVitalsChanged.AddWeakLambda(this, [this](const FTDVitals&)
	{
		RefreshVitals();
	});
	InTower.GetCombat()->OnEffectsChanged.AddUObject(this, &UTDRunPanel::UpdateClocks);
	SelectGroup(0);
	RefreshVitals();
	UpdateClocks();
}

void UTDRunPanel::NativeDestruct()
{
	if (Tower.IsValid())
	{
		Tower->OnRunChanged.RemoveAll(this);
		Tower->GetCombat()->OnVitalsChanged.RemoveAll(this);
		Tower->GetCombat()->OnEffectsChanged.RemoveAll(this);

		GetWorld()->GetTimerManager().ClearTimer(ClockTimer);
		InspectedIndex = INDEX_NONE;
		Tower.Reset();
	}
	Super::NativeDestruct();
}

void UTDRunPanel::SelectGroup(int32 Index)
{
	if (!Tower.IsValid() || Index < 0 || Index >= static_cast<int32>(ETDStatGroup::Count))
	{
		return;
	}
	if (ActiveGroup == Index)
	{
		Page = (Page + 1) % FMath::Max(1, FMath::DivideAndRoundUp(GroupStats.Num(), RowsPerPage));
	}
	else
	{
		ActiveGroup = Index;
		GroupStats.Reset();
		Page = 0;
		for (const FTDUpgradeRule& Entry : Tower->GetUpgradeRules())
		{
			if (static_cast<int32>(Entry.Group) == Index && Entry.Stat < ETDStat::Count && Entry.Stat != ETDStat::MoveSpeed)
			{
				GroupStats.AddUnique(static_cast<int32>(Entry.Stat));
			}
		}
	}
	RefreshStats();
}

FText UTDRunPanel::GroupTitle(int32 Index) const
{
	static const TCHAR* Names[] = {TEXT("物理"), TEXT("魔法"), TEXT("公共"), TEXT("防御")};
	if (Index < 0 || Index >= UE_ARRAY_COUNT(Names))
	{
		return FText::GetEmpty();
	}
	return FText::FromString(ActiveGroup == Index ? FString::Printf(TEXT("◆ %s"), Names[Index]) : FString(Names[Index]));
}

FText UTDRunPanel::GroupHint() const
{
	if (GroupStats.Num() > RowsPerPage)
	{
		return FText::FromString(FString::Printf(TEXT("第 %d 页    再次点击当前分类翻页"), Page + 1));
	}
	switch (static_cast<ETDStatGroup>(ActiveGroup))
	{
	case ETDStatGroup::Physical:
		return FText::FromString(TEXT("暴击与生命偷取适用于普攻和强化普攻"));
	case ETDStatGroup::Magic:
		return FText::FromString(TEXT("法力用于施法，法强影响部分技能的效果"));
	case ETDStatGroup::General:
		return FText::FromString(TEXT("大招同时享受技能急速和大招急速"));
	default:
		return FText::FromString(TEXT("韧性缩短常规控制时间，击飞除外"));
	}
}

int32 UTDRunPanel::RowStat(int32 Row) const
{
	const int32 Offset = Page * RowsPerPage + Row;
	return Row >= 0 && Row < RowsPerPage && GroupStats.IsValidIndex(Offset) ? GroupStats[Offset] : INDEX_NONE;
}

ESlateVisibility UTDRunPanel::RowVisibility(int32 Index) const
{
	return RowStat(Index) == INDEX_NONE ? ESlateVisibility::Collapsed : ESlateVisibility::Visible;
}

FText UTDRunPanel::StatName(int32 Index) const
{
	const FTDUpgradeRule* Rule = Tower.IsValid() ? Tower->Rule(RowStat(Index)) : nullptr;
	return Rule ? FText::FromString(Rule->Label) : FText::GetEmpty();
}

FText UTDRunPanel::StatValue(int32 Index) const
{
	Index = RowStat(Index);
	if (!Tower.IsValid())
	{
		return FText::GetEmpty();
	}
	const bool bPercent = ATDDefenseTower::IsPercent(static_cast<ETDStat>(Index));
	const float Value = Tower->Value(Index) * (bPercent ? 100.f : 1.f);
	return FText::FromString(FString::SanitizeFloat(FMath::RoundToFloat(Value * 100.f) / 100.f, 0) + (bPercent ? TEXT("%") : TEXT("")));
}

FText UTDRunPanel::StatLevel(int32 Index) const
{
	Index = RowStat(Index);
	const FTDUpgradeRule* Rule = Tower.IsValid() ? Tower->Rule(Index) : nullptr;
	return Rule ? FText::FromString(FString::Printf(TEXT("%d / %d"), Tower->Level(Index), Rule->Limit)) : FText::GetEmpty();
}

FText UTDRunPanel::Price(int32 Index) const
{
	Index = RowStat(Index);
	const FTDUpgradeRule* Rule = Tower.IsValid() ? Tower->Rule(Index) : nullptr;
	if (!Rule || Tower->Level(Index) >= Rule->Limit)
	{
		return FText::FromString(TEXT("已满"));
	}
	const TCHAR* Unit = ATDDefenseTower::IsPercent(Rule->Stat) ? TEXT("%") : TEXT("");
	return FText::FromString(FString::Printf(TEXT("+%g%s   ·   %d 金"), Rule->Amount, Unit, Rule->Cost));
}

bool UTDRunPanel::Available(int32 Index) const
{
	return Tower.IsValid() && Tower->CanBuy(RowStat(Index));
}

FText UTDRunPanel::Wallet() const
{
	return Tower.IsValid() ? FText::FromString(FString::Printf(TEXT("金币  %d      击杀  %d"), Tower->GetGold(), Tower->GetKills())) : FText::GetEmpty();
}

FText UTDRunPanel::VitalText() const
{
	if (!Tower.IsValid())
	{
		return FText::GetEmpty();
	}
	const FTDVitals& V = Tower->GetCombat()->GetVitals();
	if (V.Health <= 0.f)
	{
		return FText::FromString(FString::Printf(TEXT("守塔失败     本局击杀 %d"), Tower->GetKills()));
	}
	return FText::FromString(FString::Printf(TEXT("生命 %.0f / %.0f     法力 %.0f / %.0f     护盾 %.0f"),
		FMath::CeilToFloat(V.Health), V.MaxHealth, V.Mana, V.MaxMana, V.Shield));
}

float UTDRunPanel::HealthRatio() const
{
	if (!Tower.IsValid())
	{
		return 0.f;
	}
	const FTDVitals& V = Tower->GetCombat()->GetVitals();
	return V.MaxHealth > 0.f ? V.Health / V.MaxHealth : 0.f;
}

FString UTDRunPanel::Shortcut(FName Command) const
{
	const auto* PC = GetOwningPlayer<ATDDefenseController>();
	const FText Label = PC ? PC->KeyLabel(Command) : FText::GetEmpty();
	return Label.IsEmpty() ? TEXT("—") : Label.ToString();
}

FText UTDRunPanel::ModeText() const
{
	if (!Tower.IsValid() || !Tower->GetCombat()->IsAlive())
	{
		return FText::FromString(TEXT("重新挑战    ") + Shortcut(TEXT("Restart")));
	}
	const FString Toggle = Shortcut(TEXT("ToggleAttack"));
	return FText::FromString(Tower->IsAutomatic()
		? FString::Printf(TEXT("自动普攻   ·   开     [%s]"), *Toggle)
		: FString::Printf(TEXT("自动普攻   ·   关     [%s]     %s普攻"), *Toggle, *Shortcut(TEXT("Attack"))));
}

void UTDRunPanel::Purchase(int32 Index)
{
	if (Tower.IsValid())
	{
		Tower->Buy(RowStat(Index));
	}
}

void UTDRunPanel::ChangeMode()
{
	if (Tower.IsValid())
	{
		Tower->Command(Tower->GetCombat()->IsAlive() ? TEXT("ToggleAttack") : TEXT("Restart"));
	}
}

namespace
{
	FName SkillSlot(int32 Index)
	{
		static const FName Slots[] = {NAME_None, TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R")};
		return Index >= 0 && Index < UE_ARRAY_COUNT(Slots) ? Slots[Index] : NAME_None;
	}

	struct FSlotClock
	{
		float Left = 0.f;
		float Total = 0.f;
	};

	FSlotClock ReadClock(const ATDDefenseTower* Tower, int32 Index)
	{
		if (!Tower)
		{
			return {};
		}
		const UTDCombatComponent* Combat = Tower->GetCombat();
		const UTDAbility* Ability = Index > 0 ? Combat->FindSlot(SkillSlot(Index)) : nullptr;
		const FGameplayTag Status = Index == 0 ? Tower->GetPassiveStatus() : (Ability ? Ability->Id : FGameplayTag());
		const auto Clock = Combat->Clock(Status);
		return {Clock.Key, Clock.Value};
	}
}

void UTDRunPanel::ToggleAuto(int32 Index)
{
	if (Tower.IsValid() && Index > 0 && !SkillSlot(Index).IsNone())
	{
		Tower->ToggleAutomatic(SkillSlot(Index));
	}
}

FText UTDRunPanel::AutoLabel(int32 Index) const
{
	const FName InputSlot = SkillSlot(Index);
	if (Tower.IsValid())
	{
		if (const auto Result = Tower->FeedbackFor(InputSlot))
		{
			const TCHAR* Message = TEXT("受控");
			switch (*Result)
			{
			case ETDInputResult::Queued: Message = TEXT("排队"); break;
			case ETDInputResult::Activated: Message = TEXT("施放"); break;
			case ETDInputResult::Cancelled: Message = TEXT("取消"); break;
			case ETDInputResult::Cooldown: Message = TEXT("冷却"); break;
			case ETDInputResult::Mana: Message = TEXT("缺蓝"); break;
			case ETDInputResult::NoTarget: Message = TEXT("无目标"); break;
			case ETDInputResult::Expired: Message = TEXT("超时"); break;
			case ETDInputResult::Blocked: break;
			}
			return FText::FromString(FString::Printf(TEXT("%s %s"), *Shortcut(InputSlot), Message));
		}
	}
	const bool bAuto = Tower.IsValid() && Tower->GetCombat()->IsAutomatic(InputSlot);
	return FText::FromString(FString::Printf(TEXT("%s %s"), *Shortcut(InputSlot), bAuto ? TEXT("自动") : TEXT("手动")));
}

float UTDRunPanel::ClockFraction(int32 Index) const
{
	const FSlotClock Time = ReadClock(Tower.Get(), Index);
	return Time.Total > 0.f ? FMath::Clamp(Time.Left / Time.Total, 0.f, 1.f) : 0.f;
}

FText UTDRunPanel::ClockLabel(int32 Index) const
{
	const float Seconds = ReadClock(Tower.Get(), Index).Left;
	return Seconds > 0.f ? FText::FromString(FString::Printf(TEXT("%.1f"), FMath::CeilToFloat(Seconds * 10.f) / 10.f)) : FText::GetEmpty();
}

void UTDRunPanel::UpdateClocks()
{
	if (!Tower.IsValid())
	{
		return;
	}
	RefreshClocks();
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	for (int32 I = 0; I < 5; ++I)
	{
		if (ClockFraction(I) > 0.f)
		{
			if (!Timers.IsTimerActive(ClockTimer))
			{
				Timers.SetTimer(ClockTimer, this, &UTDRunPanel::UpdateClocks, .04f, true);
			}
			return;
		}
	}
	Timers.ClearTimer(ClockTimer);
}

UTexture2D* UTDRunPanel::HeroPortrait() const
{
	if (!Tower.IsValid())
	{
		return nullptr;
	}
	const FGameplayTag Passive = Tower->GetPassiveStatus();
	return Tower->GetPortrait(Passive.IsValid() && Tower->GetCombat()->HasStatus(Passive));
}

FText UTDRunPanel::HeroTitle() const
{
	return Tower.IsValid() ? Tower->GetHeroName() : FText::GetEmpty();
}

UTexture2D* UTDRunPanel::SkillIcon(int32 Index) const
{
	return Tower.IsValid() && Tower->GetSkillIcons().IsValidIndex(Index) ? Tower->GetSkillIcons()[Index].Get() : nullptr;
}

const FTDGrantedSkill* UTDRunPanel::InspectedSkill() const
{
	if (!Tower.IsValid() || InspectedIndex == INDEX_NONE)
	{
		return nullptr;
	}
	const FName InputSlot = SkillSlot(InspectedIndex);
	return Tower->GetLoadout().FindByPredicate([InputSlot](const FTDGrantedSkill& Skill)
	{
		const UTDAbility* Active = Cast<UTDAbility>(Skill.Ability.GetDefaultObject());
		return Skill.Ability && (Active ? Active->Slot == InputSlot : InputSlot.IsNone());
	});
}

void UTDRunPanel::InspectSkill(int32 Index)
{
	if (Index == 0 || !SkillSlot(Index).IsNone())
	{
		InspectedIndex = Index;
		RefreshTip();
	}
}

void UTDRunPanel::DismissSkill()
{
	InspectedIndex = INDEX_NONE;
	RefreshTip();
}

ESlateVisibility UTDRunPanel::TipVisibility() const
{
	return InspectedSkill() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
}

namespace
{
	int32 CurrentRank(const ATDDefenseTower& Hero, const FTDGrantedSkill& Grant)
	{
		const auto* Spec = Hero.GetCombat()->FindAbilitySpecFromClass(Grant.Ability);
		return Spec ? Spec->Level : Grant.Level;
	}

	FString NumberText(float Value)
	{
		FNumberFormattingOptions Format;
		Format.SetUseGrouping(false).SetMaximumFractionalDigits(2);
		return FText::AsNumber(Value, &Format).ToString();
	}

	// Only read editable numbers. An array follows the same one-based, clamped rank rule as the GA.
	TOptional<float> ReadNumber(const UObject& Defaults, FName Key, int32 Level)
	{
		FString EffectName;
		FString Attribute;
		if (Key.ToString().Split(TEXT("_"), &EffectName, &Attribute))
		{
			const auto* ClassField = FindFProperty<FClassProperty>(Defaults.GetClass(), *EffectName);
			if (!ClassField || !ClassField->HasAnyPropertyFlags(CPF_Edit) || !ClassField->MetaClass->IsChildOf<UGameplayEffect>())
			{
				return {};
			}
			auto* EffectClass = Cast<UClass>(ClassField->GetObjectPropertyValue_InContainer(&Defaults));
			const auto* Effect = EffectClass ? EffectClass->GetDefaultObject<UGameplayEffect>() : nullptr;
			if (!Effect)
			{
				return {};
			}
			if (Attribute == TEXT("Stacks"))
			{
				return static_cast<float>(Effect->GetStackLimitCount());
			}
			if (Attribute == TEXT("Period"))
			{
				return Effect->Period.GetValueAtLevel(Level);
			}
			float Duration = 0.f;
			if (Attribute == TEXT("Duration") && Effect->DurationMagnitude.GetStaticMagnitudeIfPossible(Level, Duration))
			{
				return Duration;
			}
			return {};
		}
		const FProperty* Field = Defaults.GetClass()->FindPropertyByName(Key);
		if (!Field || !Field->HasAnyPropertyFlags(CPF_Edit))
		{
			return {};
		}
		const void* Value = Field->ContainerPtrToValuePtr<void>(&Defaults);
		if (const auto* Array = CastField<FArrayProperty>(Field))
		{
			FScriptArrayHelper Items(Array, Value);
			if (Items.Num() == 0)
			{
				return 0.f;
			}
			Field = Array->Inner;
			Value = Items.GetRawPtr(FMath::Clamp(Level, 1, Items.Num()) - 1);
		}
		if (const auto* Number = CastField<FFloatProperty>(Field))
		{
			return Number->GetPropertyValue(Value);
		}
		if (const auto* Count = CastField<FIntProperty>(Field))
		{
			return static_cast<float>(Count->GetPropertyValue(Value));
		}
		return {};
	}
}

FText UTDRunPanel::TipTitle() const
{
	const FTDGrantedSkill* Grant = InspectedSkill();
	if (!Grant)
	{
		return FText::GetEmpty();
	}
	const FString Key = InspectedIndex == 0 ? TEXT("被动") : Shortcut(SkillSlot(InspectedIndex));
	return FText::FromString(Key + TEXT("   ·   ") + Grant->DisplayName.ToString());
}

FText UTDRunPanel::TipInfo() const
{
	const FTDGrantedSkill* Grant = InspectedSkill();
	if (!Grant)
	{
		return FText::GetEmpty();
	}
	const int32 Level = CurrentRank(*Tower, *Grant);
	FString Info = FString::Printf(TEXT("等级 %d"), Level);
	if (const auto* Ability = Cast<UTDAbility>(Grant->Ability.GetDefaultObject()))
	{
		Info += FString::Printf(TEXT("     冷却 %s 秒     法力 %s"),
			*NumberText(Ability->CooldownAt(*Tower->GetCombat(), Level)), *NumberText(Ability->CostAt(Level)));
	}
	else
	{
		Info += TEXT("     被动生效");
	}
	return FText::FromString(Info);
}

FText UTDRunPanel::TipBody() const
{
	const FTDGrantedSkill* Grant = InspectedSkill();
	if (!Grant)
	{
		return FText::GetEmpty();
	}
	const UGameplayAbility& Ability = *Grant->Ability.GetDefaultObject();
	const int32 Level = CurrentRank(*Tower, *Grant);
	const FTextFormat Pattern(Grant->Description);
	TArray<FString> Names;
	Pattern.GetFormatArgumentNames(Names);
	FFormatNamedArguments Args;
	for (const FString& Name : Names)
	{
		FString Key = Name;
		const bool bPercent = Key.RemoveFromEnd(TEXT("Pct"));
		const TOptional<float> Number = ReadNumber(Ability, FName(*Key), Level);
		Args.Add(Name, FText::FromString(Number.IsSet() ?
			NumberText(Number.GetValue() * (bPercent ? 100.f : 1.f)) + (bPercent ? TEXT("%") : TEXT("")) : TEXT("—")));
	}
	return FText::Format(Pattern, Args);
}

FText UTDRunPanel::TipAction() const
{
	if (!Tower.IsValid() || InspectedIndex <= 0)
	{
		return FText::FromString(TEXT("被动技能随战斗自动触发"));
	}
	const FName InputSlot = SkillSlot(InspectedIndex);
	return FText::FromString(FString::Printf(TEXT("按 %s 施放     ·     点击图标%s自动施放"),
		*Shortcut(InputSlot), Tower->GetCombat()->IsAutomatic(InputSlot) ? TEXT("关闭") : TEXT("开启")));
}
