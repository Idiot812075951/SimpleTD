#include "UI/TDHeroSelectPanel.h"

#include "Defense/TDDefenseController.h"
#include "Defense/TDDefenseMode.h"
#include "Defense/TDDefenseTower.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "SimpleTDHeroSelect"

void UTDHeroSelectPanel::NativeConstruct()
{
	Super::NativeConstruct();
	if (ATDDefenseController* PC = GetOwningPlayer<ATDDefenseController>())
	{
		PC->OnSelectionRejected.AddUObject(this, &ThisClass::Rejected);
	}
	bPending = false;
	ShowPage(0);
}

void UTDHeroSelectPanel::NativeDestruct()
{
	if (ATDDefenseController* PC = GetOwningPlayer<ATDDefenseController>())
	{
		PC->OnSelectionRejected.RemoveAll(this);
	}
	Super::NativeDestruct();
}

const FTDHeroEntry* UTDHeroSelectPanel::Entry(int32 Index) const
{
	const auto& Roster = ATDDefenseMode::GetRoster();
	const int32 Row = PageStart + Index;
	return Index >= 0 && Index < CardsPerPage && Roster.IsValidIndex(Row) ? &Roster[Row] : nullptr;
}

const ATDDefenseTower* UTDHeroSelectPanel::Hero(int32 Index) const
{
	return PageClasses.IsValidIndex(Index) ? PageClasses[Index].GetDefaultObject() : nullptr;
}

void UTDHeroSelectPanel::ShowPage(int32 First)
{
	PageStart = First;
	PageClasses.Reset();
	Selected = INDEX_NONE;
	for (int32 I = 0; I < CardsPerPage; ++I)
	{
		const FTDHeroEntry* Row = Entry(I);
		if (!Row)
		{
			break;
		}
		PageClasses.Add(Row->Tower.LoadSynchronous());
		if (Selected == INDEX_NONE && Hero(I))
		{
			Selected = I;
		}
	}
	bRejected = false;
	RefreshSelection();
}

void UTDHeroSelectPanel::NextPage()
{
	if (!bPending)
	{
		const int32 First = PageStart + CardsPerPage;
		ShowPage(ATDDefenseMode::GetRoster().IsValidIndex(First) ? First : 0);
	}
}

void UTDHeroSelectPanel::SelectCard(int32 Index)
{
	if (!bPending && Hero(Index))
	{
		Selected = Index;
		bRejected = false;
		RefreshSelection();
	}
}

void UTDHeroSelectPanel::ConfirmSelection()
{
	ATDDefenseController* PC = GetOwningPlayer<ATDDefenseController>();
	if (!PC || !PC->IsChoosingHero() || bPending || !Hero(Selected))
	{
		return;
	}
	bPending = true;
	RefreshSelection();
	PC->ServerChooseHero(Entry(Selected)->Id);
}

void UTDHeroSelectPanel::Rejected()
{
	bPending = false;
	bRejected = true;
	RefreshSelection();
}

FText UTDHeroSelectPanel::HeroTitle(int32 Index) const
{
	const ATDDefenseTower* Tower = Hero(Index);
	return Tower ? Tower->GetHeroName() : FText::GetEmpty();
}

FText UTDHeroSelectPanel::HeroRole(int32 Index) const
{
	const FTDHeroEntry* Row = Entry(Index);
	return Row ? Row->Role : FText::GetEmpty();
}

FText UTDHeroSelectPanel::HeroSummary(int32 Index) const
{
	const FTDHeroEntry* Row = Entry(Index);
	return Row ? Row->Summary : FText::GetEmpty();
}

UTexture2D* UTDHeroSelectPanel::HeroPortrait(int32 Index) const
{
	const ATDDefenseTower* Tower = Hero(Index);
	return Tower ? Tower->GetPortrait(false) : nullptr;
}

UTexture2D* UTDHeroSelectPanel::SkillIcon(int32 Index) const
{
	const ATDDefenseTower* Tower = Hero(Index / IconsPerCard);
	const int32 IconSlot = Index % IconsPerCard;
	return Tower && Tower->GetSkillIcons().IsValidIndex(IconSlot) ? Tower->GetSkillIcons()[IconSlot].Get() : nullptr;
}

ESlateVisibility UTDHeroSelectPanel::CardVisibility(int32 Index) const
{
	return Hero(Index) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
}

ESlateVisibility UTDHeroSelectPanel::PageVisibility() const
{
	return ATDDefenseMode::GetRoster().Num() > CardsPerPage ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
}

FLinearColor UTDHeroSelectPanel::CardTint(int32 Index) const
{
	return Index == Selected ? FLinearColor(.11f, .39f, .38f) : FLinearColor(.045f, .078f, .13f);
}

FText UTDHeroSelectPanel::CardState(int32 Index) const
{
	return Index == Selected ? LOCTEXT("Selected", "已选中") : LOCTEXT("Pick", "选择");
}

FText UTDHeroSelectPanel::ConfirmLabel() const
{
	if (bPending)
	{
		return LOCTEXT("Joining", "正在加入…");
	}
	return Hero(Selected) ? FText::Format(LOCTEXT("Confirm", "使用 {0} 出战"), HeroTitle(Selected)) : LOCTEXT("None", "没有可用英雄");
}

FText UTDHeroSelectPanel::SelectionHint() const
{
	return bRejected ? LOCTEXT("Retry", "未能加入，请重新选择。") :
		LOCTEXT("Hint", "每人守一座塔，可与队友选择相同英雄。出战后本局无法更换。");
}

#undef LOCTEXT_NAMESPACE
