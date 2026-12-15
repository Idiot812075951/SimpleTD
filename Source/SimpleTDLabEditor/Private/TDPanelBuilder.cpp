#include "TDLabToolset.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Texture2D.h"
#include "Editor.h"
#include "K2Node_CallFunction.h"
#include "K2Node_ComponentBoundEvent.h"
#include "K2Node_Event.h"
#include "K2Node_ExecutionSequence.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UI/TDRunPanel.h"
#include "UI/TDHeroSelectPanel.h"
#include "UObject/SavePackage.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintOperationUtils.h"

UMaterial* GetCooldownMaterial();

namespace
{
	const FLinearColor Paper(.86f, .92f, 1.f);
	const FLinearColor Muted(.46f, .60f, .72f);
	const FLinearColor Amber(1.f, .65f, .21f);
	const FLinearColor Mint(.31f, .91f, .72f);
	const FLinearColor Ink(.012f, .022f, .041f, .965f);

	FName Field(const TCHAR* Prefix, int32 Index)
	{
		return FName(*FString::Printf(TEXT("%s_%d"), Prefix, Index));
	}

	// Keep the 64x64 icon square inside the 74x92 clickable area.
	void FitSkillButton(UButton& Button)
	{
		FButtonStyle Style = Button.GetStyle();
		Style.SetNormalPadding(FMargin(0));
		Style.SetPressedPadding(FMargin(0, 1, 0, 0));
		Button.SetStyle(Style);
		auto* Content = CastChecked<UButtonSlot>(Button.GetContent()->Slot);
		Content->SetPadding(FMargin(0));
		Content->SetHorizontalAlignment(HAlign_Center);
		Content->SetVerticalAlignment(VAlign_Center);
	}

	// Only used when authoring a new, editable WBP. No layout code is loaded in a game build.
	struct FPanelLayout
	{
		UWidgetBlueprint* BP;
		UCanvasPanel* Canvas;
		UMaterial* Clock;

		template<class T>
		T* Add(FName Name = NAME_None)
		{
			T* W = BP->WidgetTree->ConstructWidget<T>(T::StaticClass(), Name);
			W->bIsVariable = !Name.IsNone();
			BP->OnVariableAdded(W->GetFName());
			return W;
		}

		UTextBlock* Text(const TCHAR* Label, float Size, FLinearColor Color, FName Name = NAME_None)
		{
			UTextBlock* W = Add<UTextBlock>(Name);
			W->SetText(FText::FromString(Label));
			W->SetColorAndOpacity(FSlateColor(Color));
			W->SetFontSize(Size);
			return W;
		}

		USizeBox* Box(UWidget* Child, float X, float Y)
		{
			USizeBox* Size = Add<USizeBox>();
			Size->SetWidthOverride(X);
			Size->SetHeightOverride(Y);
			Size->AddChild(Child);
			return Size;
		}

		void Place(UWidget* Child, FAnchors Anchors, EHorizontalAlignment H, EVerticalAlignment V)
		{
			UScaleBox* Scale = Add<UScaleBox>();
			Scale->SetStretch(EStretch::ScaleToFit);
			UScaleBoxSlot* Fit = CastChecked<UScaleBoxSlot>(Scale->AddChild(Child));
			Fit->SetHorizontalAlignment(H);
			Fit->SetVerticalAlignment(V);
			UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Scale);
			Slot->SetAnchors(Anchors);
			Slot->SetOffsets(FMargin(0.f));
		}

		UBorder* Plate(UWidget* Child, FLinearColor Color, float Margin, FName Name = NAME_None)
		{
			UBorder* Border = Add<UBorder>(Name);
			Border->SetBrushColor(Color);
			Border->SetPadding(FMargin(Margin));
			Border->SetVerticalAlignment(VAlign_Center);
			Border->AddChild(Child);
			return Border;
		}

		UButton* Button(FName Id, UTextBlock* Caption)
		{
			UButton* W = Add<UButton>(Id);
			W->SetBackgroundColor(FLinearColor(.085f, .245f, .275f));
			W->AddChild(Caption);
			return W;
		}

		void Build()
		{
			UVerticalBox* Stats = Add<UVerticalBox>();
			Stats->AddChildToVerticalBox(Text(TEXT("英雄属性"), 29, Paper));
			Stats->AddChildToVerticalBox(Text(TEXT("金币  0      击杀  0"), 22, Amber, TEXT("WalletText")))->SetPadding(FMargin(0, 5, 0, 15));
			UHorizontalBox* Tabs = Add<UHorizontalBox>();
			for (int32 I = 0; I < 4; ++I)
			{
				UButton* Tab = Button(Field(TEXT("Group"), I), Text(TEXT("分类"), 18, Paper, Field(TEXT("TabTitle"), I)));
				Tab->SetBackgroundColor(FLinearColor(.07f,.127f,.205f));
				Tabs->AddChildToHorizontalBox(Box(Tab, 108, 44))->SetPadding(FMargin(0,0,5,0));
			}
			Stats->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0,0,0,14));
			for (int32 I = 0; I < UTDRunPanel::RowsPerPage; ++I)
			{
				UHorizontalBox* Row = Add<UHorizontalBox>();
				auto Cell = [&](UWidget* W, float Width)
				{
					USizeBox* Size = Box(W, Width, 42);
					CastChecked<USizeBoxSlot>(W->Slot)->SetVerticalAlignment(VAlign_Center);
					Row->AddChildToHorizontalBox(Size)->SetVerticalAlignment(VAlign_Center);
				};
				Cell(Text(TEXT("属性"), 18, Paper, Field(TEXT("Stat"), I)), 144);
				Cell(Text(TEXT("0"), 19, Mint, Field(TEXT("Value"), I)), 77);
				Cell(Text(TEXT("0 / 5"), 16, Muted, Field(TEXT("Level"), I)), 61);
				UButton* Buy = Button(Field(TEXT("Buy"), I), Text(TEXT("+10   ·   10 金"), 16, Amber, Field(TEXT("Price"), I)));
				Row->AddChildToHorizontalBox(Box(Buy, 150, 42));
				Stats->AddChildToVerticalBox(Plate(Row, (I % 2) ? FLinearColor(.031f,.053f,.079f) :
					FLinearColor(.018f,.032f,.052f), 8, Field(TEXT("Row"), I)))->SetPadding(FMargin(0, 0, 0, 5));
			}
			Stats->AddChildToVerticalBox(Text(TEXT("属性说明"), 16, Muted, TEXT("Hint")))->SetPadding(FMargin(0, 12, 0, 0));
			Place(Box(Plate(Stats, Ink, 19), 492, 686), FAnchors(.714f,.028f,.986f,.972f), HAlign_Right, VAlign_Center);

			UVerticalBox* Status = Add<UVerticalBox>();
			Status->AddChildToVerticalBox(Text(TEXT("生命    法力    护盾"), 19, Paper, TEXT("VitalTextBlock")));
			UProgressBar* Health = Add<UProgressBar>(TEXT("HealthBar"));
			Health->SetFillColorAndOpacity(Mint);
			Status->AddChildToVerticalBox(Box(Health, 532, 12))->SetPadding(FMargin(0, 10, 0, 0));
			Place(Box(Plate(Status, Ink, 15), 566, 86), FAnchors(.018f,.028f,.394f,.155f), HAlign_Left, VAlign_Top);
			UButton* Mode = Button(TEXT("ModeButton"), Text(TEXT("自动普攻"), 19, Paper, TEXT("ModeLabel")));
			Place(Box(Mode, 437, 55), FAnchors(.018f,.874f,.30f,.963f), HAlign_Left, VAlign_Bottom);

			UHorizontalBox* Bar = Add<UHorizontalBox>();
			const TCHAR* Ids[] = {TEXT("Passive"), TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R")};
			for (int32 I = 0; I < UE_ARRAY_COUNT(Ids); ++I)
			{
				const TCHAR* Id = Ids[I];
				const FString Path = FString::Printf(TEXT("/Game/Darius/Icons/T_Darius_%s.T_Darius_%s"), Id, Id);
				UImage* Icon = Add<UImage>();
				Icon->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr, *Path));
				UVerticalBox* Skill = Add<UVerticalBox>();
				UOverlay* Stack = Add<UOverlay>();
				UOverlaySlot* Picture = Stack->AddChildToOverlay(Icon);
				Picture->SetHorizontalAlignment(HAlign_Fill);
				Picture->SetVerticalAlignment(VAlign_Fill);
				UImage* Mask = Add<UImage>(Field(TEXT("Shade"), I));
				Mask->SetBrushFromMaterial(Clock);
				UOverlaySlot* Layer = Stack->AddChildToOverlay(Mask);
				Layer->SetHorizontalAlignment(HAlign_Fill);
				Layer->SetVerticalAlignment(VAlign_Fill);
				UTextBlock* Timer = Text(TEXT(""), 21, I == 0 ? Amber : Paper, Field(TEXT("Timer"), I));
				Timer->SetShadowColorAndOpacity(FLinearColor::Black);
				Timer->SetShadowOffset(FVector2D(1.5, 1.5));
				UOverlaySlot* Label = Stack->AddChildToOverlay(Timer);
				Label->SetHorizontalAlignment(HAlign_Center);
				Label->SetVerticalAlignment(VAlign_Center);
				Skill->AddChildToVerticalBox(Box(Stack, 64, 64));
				if (I == 0)
				{
					Skill->AddChildToVerticalBox(Text(TEXT("被动"), 15, Paper))->SetHorizontalAlignment(HAlign_Center);
					Bar->AddChildToHorizontalBox(Skill)->SetPadding(FMargin(5, 2));
					continue;
				}
				UButton* Toggle = Add<UButton>(Field(TEXT("Auto"), I));
				Toggle->SetBackgroundColor(FLinearColor(.085f, .245f, .275f));
				Toggle->SetToolTipText(FText::FromString(TEXT("点击切换该技能的自动释放，按键仍可手动释放")));
				Toggle->AddChild(Skill);
				FitSkillButton(*Toggle);
				Skill->AddChildToVerticalBox(Text(Id, 14, Paper, Field(TEXT("Switch"), I)))->SetHorizontalAlignment(HAlign_Center);
				Bar->AddChildToHorizontalBox(Box(Toggle, 74, 92))->SetPadding(FMargin(3, 0));
			}
			Place(Box(Plate(Bar, Ink, 9), 414, 112), FAnchors(.31f,.804f,.55f,.972f), HAlign_Center, VAlign_Bottom);
		}
	};

	struct FPanelGraph
	{
		UWidgetBlueprint* BP;
		UEdGraph* Graph;
		bool bValid = true;

		void Wire(UEdGraphPin* Output, UEdGraphPin* Input)
		{
			if (!Output || !Input || !Graph->GetSchema()->TryCreateConnection(Output, Input))
			{
				bValid = false;
				UE_LOG(LogTemp, Error, TEXT("RunPanel connection failed: %s -> %s"),
					Output ? *Output->PinName.ToString() : TEXT("?"), Input ? *Input->PinName.ToString() : TEXT("?"));
			}
		}

		UK2Node_CallFunction* Call(UClass* Owner, FName Method, int32 X, int32 Y, int32 Index = -1)
		{
			FGraphNodeCreator<UK2Node_CallFunction> NewNode(*Graph);
			UK2Node_CallFunction* CallNode = NewNode.CreateNode();
			CallNode->SetFromFunction(Owner->FindFunctionByName(Method));
			CallNode->NodePosX = X;
			CallNode->NodePosY = Y;
			NewNode.Finalize();
			if (Index >= 0)
			{
				if (UEdGraphPin* Pin = CallNode->FindPin(TEXT("Index")))
				{
					Graph->GetSchema()->TrySetDefaultValue(*Pin, FString::FromInt(Index));
				}
				else
				{
					bValid = false;
				}
			}
			return CallNode;
		}

		void Click(FName Control, FName Method, int32 Index, int32 Y, FName Delegate = TEXT("OnClicked"))
		{
			FObjectProperty* Property = FindFProperty<FObjectProperty>(BP->SkeletonGeneratedClass, Control);
			if (!Property)
			{
				bValid = false;
				UE_LOG(LogTemp, Error, TEXT("Missing WBP property %s"), *Control.ToString());
				return;
			}
			FGraphNodeCreator<UK2Node_ComponentBoundEvent> NewNode(*Graph);
			UK2Node_ComponentBoundEvent* Event = NewNode.CreateNode();
			Event->InitializeComponentBoundEventParams(Property, FindFProperty<FMulticastDelegateProperty>(UButton::StaticClass(), Delegate));
			Event->NodePosX = -1050;
			Event->NodePosY = Y;
			NewNode.Finalize();
			Wire(Event->FindPin(UEdGraphSchema_K2::PN_Then), Call(BP->ParentClass, Method, -680, Y, Index)->GetExecPin());
		}

		UEdGraphPin* Start(FName EventName, int32 Y)
		{
			FGraphNodeCreator<UK2Node_Event> NewNode(*Graph);
			UK2Node_Event* Event = NewNode.CreateNode();
			Event->EventReference.SetExternalMember(EventName, BP->ParentClass);
			Event->bOverrideFunction = true;
			Event->NodePosX = -310;
			Event->NodePosY = Y;
			NewNode.Finalize();
			return Event->FindPin(UEdGraphSchema_K2::PN_Then);
		}

		UEdGraphPin* Set(UEdGraphPin* Exec, FName Target, FName Query, int32 Index, int32 X, int32 Y)
		{
			FGraphNodeCreator<UK2Node_VariableGet> NewNode(*Graph);
			UK2Node_VariableGet* Variable = NewNode.CreateNode();
			Variable->VariableReference.SetSelfMember(Target);
			Variable->NodePosX = X;
			Variable->NodePosY = Y + 95;
			NewNode.Finalize();
			const bool bEnabled = Query == TEXT("Available");
			const bool bBar = Query == TEXT("HealthRatio");
			const bool bVisibility = Query == TEXT("RowVisibility") || Query == TEXT("TipVisibility") ||
				Query == TEXT("CardVisibility") || Query == TEXT("PageVisibility");
			const bool bImage = Query == TEXT("SkillIcon") || Query == TEXT("HeroPortrait");
			UClass* Owner = UTextBlock::StaticClass();
			FName Method = TEXT("SetText");
			FName Parameter = TEXT("InText");
			if (bVisibility || bEnabled)
			{
				Owner = UWidget::StaticClass();
				Method = bVisibility ? TEXT("SetVisibility") : TEXT("SetIsEnabled");
				Parameter = bVisibility ? TEXT("InVisibility") : TEXT("bInIsEnabled");
			}
			else if (Query == TEXT("CardTint"))
			{
				Owner = UButton::StaticClass();
				Method = TEXT("SetBackgroundColor");
				Parameter = TEXT("InBackgroundColor");
			}
			else if (bBar)
			{
				Owner = UProgressBar::StaticClass();
				Method = TEXT("SetPercent");
				Parameter = TEXT("InPercent");
			}
			else if (bImage)
			{
				Owner = UImage::StaticClass();
				Method = TEXT("SetBrushFromTexture");
				Parameter = TEXT("Texture");
			}
			UK2Node_CallFunction* Setter = Call(Owner, Method, X + 270, Y);
			UK2Node_CallFunction* Reader = Call(BP->ParentClass, Query, X, Y + 150, Index);
			Wire(Exec, Setter->GetExecPin());
			Wire(Variable->FindPin(Target), Setter->FindPin(UEdGraphSchema_K2::PN_Self));
			Wire(Reader->GetReturnValuePin(), Setter->FindPin(Parameter));
			return Setter->GetThenPin();
		}

		UEdGraphPin* DrawClock(UEdGraphPin* Exec, int32 Index, int32 X, int32 Y)
		{
			const FName Target = Field(TEXT("Shade"), Index);
			FGraphNodeCreator<UK2Node_VariableGet> NewNode(*Graph);
			UK2Node_VariableGet* Variable = NewNode.CreateNode();
			Variable->VariableReference.SetSelfMember(Target);
			Variable->NodePosX = X;
			Variable->NodePosY = Y + 120;
			NewNode.Finalize();
			UK2Node_CallFunction* GetMID = Call(UImage::StaticClass(), TEXT("GetDynamicMaterial"), X + 190, Y);
			UK2Node_CallFunction* Apply = Call(UMaterialInstanceDynamic::StaticClass(), TEXT("SetScalarParameterValue"), X + 600, Y);
			UK2Node_CallFunction* Read = Call(UTDRunPanel::StaticClass(), TEXT("ClockFraction"), X + 260, Y + 180, Index);
			Wire(Exec, GetMID->GetExecPin());
			Wire(Variable->FindPin(Target), GetMID->FindPin(UEdGraphSchema_K2::PN_Self));
			Wire(GetMID->GetThenPin(), Apply->GetExecPin());
			Wire(GetMID->GetReturnValuePin(), Apply->FindPin(UEdGraphSchema_K2::PN_Self));
			Graph->GetSchema()->TrySetDefaultValue(*Apply->FindPinChecked(TEXT("ParameterName")), TEXT("Remaining"));
			Wire(Read->GetReturnValuePin(), Apply->FindPin(TEXT("Value")));
			return Set(Apply->GetThenPin(), Field(TEXT("Timer"), Index), TEXT("ClockLabel"), Index, X + 1030, Y);
		}

		bool Build()
		{
			Click(TEXT("ModeButton"), TEXT("ChangeMode"), -1, -540);
			UEdGraphPin* Flow = Set(Start(TEXT("RefreshVitals"), -540), TEXT("VitalTextBlock"), TEXT("VitalText"), -1, 0, -540);
			Flow = Set(Flow, TEXT("HealthBar"), TEXT("HealthRatio"), -1, 620, -540);
			Flow = Set(Flow, TEXT("ModeLabel"), TEXT("ModeText"), -1, 1240, -540);
			for (int32 I = 1; I <= 4; ++I)
			{
				Click(Field(TEXT("Auto"), I), TEXT("ToggleAuto"), I, -1500 - 300 * I);
				Flow = Set(Flow, Field(TEXT("Switch"), I), TEXT("AutoLabel"), I, 1240 + 620 * I, -540);
			}
			Flow = Start(TEXT("RefreshClocks"), -1270);
			for (int32 I = 0; I < 5; ++I)
			{
				Flow = DrawClock(Flow, I, 1650 * I, -1270);
			}
			Flow = Set(Start(TEXT("RefreshStats"), -200), TEXT("WalletText"), TEXT("Wallet"), -1, 0, -200);
			FGraphNodeCreator<UK2Node_ExecutionSequence> NewNode(*Graph);
			UK2Node_ExecutionSequence* Sequence = NewNode.CreateNode();
			Sequence->NodePosX = 650;
			Sequence->NodePosY = -200;
			NewNode.Finalize();
			Wire(Flow, Sequence->FindPin(UEdGraphSchema_K2::PN_Execute));
			for (int32 I = 0; I < UTDRunPanel::RowsPerPage + 5; ++I)
			{
				if (I >= 2)
				{
					Sequence->AddInputPin();
				}
				const int32 Y = I * 340;
				if (I < 4)
				{
					Click(Field(TEXT("Group"), I), TEXT("SelectGroup"), I, Y);
					Set(Sequence->GetThenPinGivenIndex(I), Field(TEXT("TabTitle"), I), TEXT("GroupTitle"), I, 1040, Y);
					continue;
				}
				if (I == 4)
				{
					Set(Sequence->GetThenPinGivenIndex(I), TEXT("Hint"), TEXT("GroupHint"), -1, 1040, Y);
					continue;
				}
				const int32 Row = I - 5;
				Click(Field(TEXT("Buy"), Row), TEXT("Purchase"), Row, Y);
				Flow = Set(Sequence->GetThenPinGivenIndex(I), Field(TEXT("Row"), Row), TEXT("RowVisibility"), Row, 1040, Y);
				Flow = Set(Flow, Field(TEXT("Stat"), Row), TEXT("StatName"), Row, 1660, Y);
				Flow = Set(Flow, Field(TEXT("Value"), Row), TEXT("StatValue"), Row, 2280, Y);
				Flow = Set(Flow, Field(TEXT("Level"), Row), TEXT("StatLevel"), Row, 2900, Y);
				Flow = Set(Flow, Field(TEXT("Price"), Row), TEXT("Price"), Row, 3520, Y);
				Set(Flow, Field(TEXT("Buy"), Row), TEXT("Available"), Row, 4140, Y);
			}
			return bValid;
		}
	};
}

FString BuildDefensePanel()
{
	const FString Path = TEXT("/Game/UI/WBP_GASPanel");
	if (FPackageName::DoesPackageExist(Path))
	{
		// Migrate only the first generated layout, preserving the user's event graph.
		UWidgetBlueprint* Existing = LoadObject<UWidgetBlueprint>(nullptr, *Path);
		if (!Existing || !Existing->WidgetTree || Existing->GetOutermost()->IsDirty())
		{
			return TEXT("Panel unavailable or has unsaved edits");
		}
		bool bChanged = false;
		for (int32 Index = 1; Index <= 4; ++Index)
		{
			UButton* Button = Cast<UButton>(Existing->WidgetTree->FindWidget(Field(TEXT("Auto"), Index)));
			if (Button && Button->GetContent() && (Button->GetStyle().NormalPadding.Left > 0.f || CastChecked<UButtonSlot>(Button->GetContent()->Slot)->GetPadding().Left > 0.f))
			{
				Button->Modify();
				FitSkillButton(*Button);
				bChanged = true;
			}
		}
		if (!bChanged)
		{
			return TEXT("OK");
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(Existing);
		FKismetEditorUtilities::CompileBlueprint(Existing);
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		const FString Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
		return Existing->Status != BS_Error && UPackage::SavePackage(Existing->GetOutermost(), Existing, *Filename, SaveArgs)
			? TEXT("OK") : TEXT("Panel migration failed");
	}
	UMaterial* Clock = GetCooldownMaterial();
	if (!Clock)
	{
		return TEXT("Clock material failed");
	}
	UPackage* Package = CreatePackage(*Path);
	UWidgetBlueprint* BP = FWidgetBlueprintOperationUtils::CreateWidgetBlueprint(Package, TEXT("WBP_GASPanel"), BPTYPE_Normal,
		UTDRunPanel::StaticClass(), UCanvasPanel::StaticClass(), NAME_None, false);
	if (!BP || !BP->WidgetTree || BP->UbergraphPages.IsEmpty())
	{
		return TEXT("Could not create WBP");
	}
	FPanelLayout Layout{BP, CastChecked<UCanvasPanel>(BP->WidgetTree->RootWidget), Clock};
	Layout.Build();
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
	FKismetEditorUtilities::CompileBlueprint(BP);
	FPanelGraph Events{BP, BP->UbergraphPages[0]};
	if (!Events.Build())
	{
		return TEXT("Panel graph wiring failed");
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
	FKismetEditorUtilities::CompileBlueprint(BP);
	if (BP->Status == BS_Error || !BP->GeneratedClass)
	{
		return TEXT("Panel compile failed");
	}
	FAssetRegistryModule::AssetCreated(BP);
	BP->MarkPackageDirty();
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	const FString File = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
	return UPackage::SavePackage(Package, BP, *File, Args) ? TEXT("OK") : TEXT("Panel save failed");
}

FString UTDLabToolset::UpgradeDefenseHUD()
{
	const FString Path = TEXT("/Game/UI/WBP_GASPanel");
	UWidgetBlueprint* BP = LoadObject<UWidgetBlueprint>(nullptr, *Path);
	if (!BP || !BP->WidgetTree || BP->UbergraphPages.IsEmpty() || BP->GetOutermost()->IsDirty() || GEditor->PlayWorld)
	{
		return TEXT("Requires saved panel outside PIE");
	}
	auto* Tree = BP->WidgetTree.Get();
	const FAnchors GuideAnchors(.018f, .335f, .352f, .784f);
	const auto FitPortrait = [](UImage* Image)
	{
		// The border slot re-applies its alignment when UMG builds the live widget.
		auto* Content = CastChecked<UBorderSlot>(Image->Slot);
		Content->Modify();
		Content->SetHorizontalAlignment(HAlign_Fill);
		Content->SetVerticalAlignment(VAlign_Fill);
		Image->Modify();
		Image->SetDesiredSizeOverride(FVector2D(94.f, 94.f));
	};
	auto SaveGuide = [BP, &Path]()
	{
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
		FKismetEditorUtilities::CompileBlueprint(BP);
		if (!BP->GeneratedClass || BP->Status == BS_Error)
		{
			return FString(TEXT("Guide graph compile failed"));
		}
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		const FString File = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
		return FString(UPackage::SavePackage(BP->GetOutermost(), BP, *File, Args) ? TEXT("Saved WBP_GASPanel") : TEXT("Save failed"));
	};
	if (auto* Tip = Tree->FindWidget(TEXT("SkillTip")))
	{
		auto* Picture = Cast<UImage>(Tree->FindWidget(TEXT("PortraitImage")));
		auto* Frame = Picture ? Cast<UBorder>(Picture->GetParent()) : nullptr;
		auto* Scale = Cast<UScaleBox>(Tip->GetParent());
		auto* Anchor = Scale ? Cast<UCanvasPanelSlot>(Scale->Slot) : nullptr;
		if (!Frame || !Anchor || !FMath::IsNearlyEqual(Anchor->GetAnchors().Maximum.Y, .855, .0001))
		{
			return TEXT("Existing guide preserved");
		}
		BP->Modify();
		Frame->Modify();
		FitPortrait(Picture);
		Anchor->Modify();
		Anchor->SetAnchors(GuideAnchors);
		return SaveGuide();
	}
	auto* Canvas = Cast<UCanvasPanel>(Tree->RootWidget);
	auto* Vital = Tree->FindWidget(TEXT("VitalTextBlock"));
	auto* Status = Vital ? Cast<UVerticalBox>(Vital->GetParent()) : nullptr;
	auto* Panel = Status ? Cast<UBorder>(Status->GetParent()) : nullptr;
	auto* Size = Panel ? Cast<USizeBox>(Panel->GetParent()) : nullptr;
	auto* Mask = Tree->FindWidget(TEXT("Shade_0"));
	auto* First = Mask ? Mask->GetParent() : nullptr;
	auto* IconSize = First ? First->GetParent() : nullptr;
	auto* Passive = IconSize ? Cast<UVerticalBox>(IconSize->GetParent()) : nullptr;
	auto* Bar = Passive ? Cast<UHorizontalBox>(Passive->GetParent()) : nullptr;
	if (!Canvas || !Size || !Bar || Bar->GetChildAt(0) != Passive)
	{
		return TEXT("Unexpected panel hierarchy");
	}
	TArray<UImage*> Icons;
	for (int32 I = 0; I < 5; ++I)
	{
		auto* Shade = Tree->FindWidget(Field(TEXT("Shade"), I));
		auto* Stack = Shade ? Cast<UOverlay>(Shade->GetParent()) : nullptr;
		auto* Icon = Stack ? Cast<UImage>(Stack->GetChildAt(0)) : nullptr;
		if (!Icon || (I > 0 && !Cast<UButton>(Tree->FindWidget(Field(TEXT("Auto"), I)))))
		{
			return TEXT("Missing existing control ") + FString::FromInt(I);
		}
		Icons.Add(Icon);
	}

	BP->Modify();
	Tree->Modify();
	FPanelLayout Layout{BP, Canvas, nullptr};
	Panel->RemoveChild(Status);
	auto* Head = Layout.Add<UHorizontalBox>();
	Panel->AddChild(Head);
	Panel->SetPadding(FMargin(12));
	auto* Avatar = Layout.Add<UImage>(TEXT("PortraitImage"));
	auto* Frame = Layout.Plate(Avatar, Amber, 2);
	FitPortrait(Avatar);
	Head->AddChildToHorizontalBox(Layout.Box(Frame, 98, 98))->SetPadding(FMargin(0, 0, 16, 0));
	Head->AddChildToHorizontalBox(Status)->SetVerticalAlignment(VAlign_Center);
	auto* Name = Layout.Text(TEXT("英雄"), 22, Amber, TEXT("HeroLabel"));
	auto* TitleSlot = CastChecked<UVerticalBoxSlot>(Status->InsertChildAt(0, Name));
	TitleSlot->SetPadding(FMargin(0, 0, 0, 4));
	Size->SetWidthOverride(680);
	Size->SetHeightOverride(126);

	Bar->RemoveChild(Passive);
	auto* PassiveButton = Layout.Add<UButton>(TEXT("Auto_0"));
	PassiveButton->SetBackgroundColor(FLinearColor(.08f, .135f, .17f));
	PassiveButton->AddChild(Passive);
	FitSkillButton(*PassiveButton);
	auto* BarSlot = CastChecked<UHorizontalBoxSlot>(Bar->InsertChildAt(0, Layout.Box(PassiveButton, 74, 92)));
	BarSlot->SetPadding(FMargin(3, 0));
	for (int32 I = 0; I < Icons.Num(); ++I)
	{
		Icons[I]->Modify();
		Icons[I]->bIsVariable = true;
		Icons[I]->SetBrushFromTexture(nullptr);
		auto* Toggle = CastChecked<UButton>(Tree->FindWidget(Field(TEXT("Auto"), I)));
		Toggle->Modify();
		Toggle->SetToolTipText(FText::GetEmpty());
	}

	auto* Card = Layout.Add<UVerticalBox>();
	auto* Heading = Layout.Add<UHorizontalBox>();
	Heading->AddChildToHorizontalBox(Layout.Text(TEXT("技能名称"), 23, Amber, TEXT("TipName")));
	Card->AddChildToVerticalBox(Heading);
	Card->AddChildToVerticalBox(Layout.Text(TEXT("等级"), 16, Mint, TEXT("TipMeta")))->SetPadding(FMargin(0, 4, 0, 10));
	auto* Body = Layout.Text(TEXT("技能说明"), 18, Paper, TEXT("TipDescription"));
	Body->SetWrapTextAt(536.f);
	Body->SetLineHeightPercentage(1.12f);
	Card->AddChildToVerticalBox(Body);
	Card->AddChildToVerticalBox(Layout.Text(TEXT("操作提示"), 15, Muted, TEXT("TipControls")))->SetPadding(FMargin(0, 12, 0, 0));
	auto* Width = Layout.Add<USizeBox>();
	Width->SetWidthOverride(544.f);
	Width->AddChild(Card);
	auto* Content = Layout.Plate(Width, Ink, 18);
	auto* Shell = Layout.Plate(Content, FLinearColor(.15f, .45f, .43f, 1.f), 2, TEXT("SkillTip"));
	Layout.Place(Shell, GuideAnchors, HAlign_Center, VAlign_Bottom);
	Shell->SetVisibility(ESlateVisibility::Collapsed);

	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
	FKismetEditorUtilities::CompileBlueprint(BP);
	if (BP->Status == BS_Error)
	{
		return TEXT("Layout compile failed");
	}
	FPanelGraph Events{BP, BP->UbergraphPages[0]};
	UEdGraphPin* Flow = Events.Start(TEXT("RefreshIdentity"), -3390);
	Flow = Events.Set(Flow, TEXT("PortraitImage"), TEXT("HeroPortrait"), -1, 0, -3390);
	Flow = Events.Set(Flow, TEXT("HeroLabel"), TEXT("HeroTitle"), -1, 620, -3390);
	for (int32 I = 0; I < Icons.Num(); ++I)
	{
		Flow = Events.Set(Flow, Icons[I]->GetFName(), TEXT("SkillIcon"), I, 1240 + I * 620, -3390);
		Events.Click(Field(TEXT("Auto"), I), TEXT("InspectSkill"), I, -4280 - I * 520, TEXT("OnHovered"));
		Events.Click(Field(TEXT("Auto"), I), TEXT("DismissSkill"), -1, -4520 - I * 520, TEXT("OnUnhovered"));
	}
	Flow = Events.Start(TEXT("RefreshTip"), -3840);
	Flow = Events.Set(Flow, TEXT("TipName"), TEXT("TipTitle"), -1, 0, -3840);
	Flow = Events.Set(Flow, TEXT("TipMeta"), TEXT("TipInfo"), -1, 620, -3840);
	Flow = Events.Set(Flow, TEXT("TipDescription"), TEXT("TipBody"), -1, 1240, -3840);
	Flow = Events.Set(Flow, TEXT("TipControls"), TEXT("TipAction"), -1, 1860, -3840);
	Events.Set(Flow, TEXT("SkillTip"), TEXT("TipVisibility"), -1, 2480, -3840);
	if (!Events.bValid)
	{
		return TEXT("Guide wiring failed");
	}
	return SaveGuide();
}

FString UTDLabToolset::BuildHeroSelection()
{
	const FString Path = TEXT("/Game/UI/WBP_HeroSelect");
	if (GEditor->PlayWorld || FPackageName::DoesPackageExist(Path) || FindPackage(nullptr, *Path))
	{
		return TEXT("PIE active or widget already exists");
	}
	UPackage* Package = CreatePackage(*Path);
	UWidgetBlueprint* BP = FWidgetBlueprintOperationUtils::CreateWidgetBlueprint(Package, TEXT("WBP_HeroSelect"), BPTYPE_Normal,
		UTDHeroSelectPanel::StaticClass(), UCanvasPanel::StaticClass(), NAME_None, false);
	if (!BP || !BP->WidgetTree || BP->UbergraphPages.IsEmpty())
	{
		return TEXT("Missing widget tree");
	}
	UCanvasPanel* Root = CastChecked<UCanvasPanel>(BP->WidgetTree->RootWidget);
	FPanelLayout L{BP, Root, nullptr};
	UBorder* Backdrop = L.Add<UBorder>();
	Backdrop->SetBrushColor(FLinearColor(.006f, .015f, .029f, 1.f));
	UCanvasPanelSlot* Back = Root->AddChildToCanvas(Backdrop);
	Back->SetAnchors(FAnchors(0, 0, 1, 1));
	Back->SetOffsets(FMargin(0.f));

	auto Center = [](UVerticalBox* Column, UWidget* Row, float Top)
	{
		UVerticalBoxSlot* Slot = Column->AddChildToVerticalBox(Row);
		Slot->SetHorizontalAlignment(HAlign_Center);
		Slot->SetPadding(FMargin(0, Top, 0, 0));
	};
	auto Caption = [&L](const TCHAR* Value, int32 Size, FLinearColor Color, FName Name = NAME_None)
	{
		UTextBlock* Label = L.Text(Value, Size, Color, Name);
		Label->SetJustification(ETextJustify::Center);
		return Label;
	};
	UVerticalBox* Main = L.Add<UVerticalBox>();
	Center(Main, Caption(TEXT("选择出战英雄"), 36, Paper), 0);
	Center(Main, Caption(TEXT("选择规则"), 16, Muted, TEXT("PickHint")), 10);
	UHorizontalBox* Cards = L.Add<UHorizontalBox>();
	Center(Main, Cards, 28);
	constexpr int32 Count = UTDHeroSelectPanel::CardsPerPage;
	constexpr int32 Skills = UTDHeroSelectPanel::IconsPerCard;
	for (int32 I = 0; I < Count; ++I)
	{
		UVerticalBox* Card = L.Add<UVerticalBox>();
		UImage* Portrait = L.Add<UImage>(Field(TEXT("Face"), I));
		Center(Card, L.Plate(L.Box(Portrait, 126, 126), Amber, 2), 6);
		Center(Card, Caption(TEXT("英雄"), 25, Paper, Field(TEXT("Title"), I)), 16);
		Center(Card, Caption(TEXT("定位"), 16, Mint, Field(TEXT("Role"), I)), 4);
		UHorizontalBox* Icons = L.Add<UHorizontalBox>();
		for (int32 J = 0; J < Skills; ++J)
		{
			UImage* Image = L.Add<UImage>(Field(TEXT("Icon"), I * Skills + J));
			Icons->AddChildToHorizontalBox(L.Plate(L.Box(Image, 42, 42), Ink, 2))->SetPadding(FMargin(3, 0));
		}
		Center(Card, Icons, 21);
		UTextBlock* Description = Caption(TEXT("玩法"), 16, Paper, Field(TEXT("Summary"), I));
		Description->SetWrapTextAt(264.f);
		Description->SetLineHeightPercentage(1.18f);
		Center(Card, L.Box(Description, 270, 62), 17);
		Center(Card, Caption(TEXT("选择"), 17, Amber, Field(TEXT("Choice"), I)), 5);
		UButton* Pick = L.Add<UButton>(Field(TEXT("Pick"), I));
		UButtonSlot* Slot = CastChecked<UButtonSlot>(Pick->AddChild(L.Box(Card, 310, 426)));
		Slot->SetPadding(FMargin(8, 12));
		Cards->AddChildToHorizontalBox(Pick)->SetPadding(FMargin(10, 0));
	}
	UHorizontalBox* Actions = L.Add<UHorizontalBox>();
	Center(Main, Actions, 27);
	UButton* Next = L.Button(TEXT("NextHeroes"), Caption(TEXT("下一组"), 18, Paper));
	Actions->AddChildToHorizontalBox(Next)->SetPadding(FMargin(0, 0, 14, 0));
	UButton* Confirm = L.Add<UButton>(TEXT("ConfirmHero"));
	Confirm->SetBackgroundColor(Amber);
	UTextBlock* Label = Caption(TEXT("出战"), 21, FLinearColor(.016f, .035f, .055f), TEXT("ConfirmText"));
	auto* ConfirmSlot = CastChecked<UButtonSlot>(Confirm->AddChild(Label));
	ConfirmSlot->SetHorizontalAlignment(HAlign_Center);
	ConfirmSlot->SetVerticalAlignment(VAlign_Center);
	Actions->AddChildToHorizontalBox(L.Box(Confirm, 362, 62));
	L.Place(Main, FAnchors(.045f, .055f, .955f, .945f), HAlign_Center, VAlign_Center);

	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
	FKismetEditorUtilities::CompileBlueprint(BP);
	if (BP->Status == BS_Error)
	{
		return TEXT("Selection layout compile failed");
	}
	FPanelGraph Graph{BP, BP->UbergraphPages[0]};
	Graph.Click(TEXT("ConfirmHero"), TEXT("ConfirmSelection"), -1, -800);
	Graph.Click(TEXT("NextHeroes"), TEXT("NextPage"), -1, -520);
	UEdGraphPin* Flow = Graph.Start(TEXT("RefreshSelection"), -200);
	Flow = Graph.Set(Flow, TEXT("ConfirmText"), TEXT("ConfirmLabel"), -1, 0, -200);
	Flow = Graph.Set(Flow, TEXT("PickHint"), TEXT("SelectionHint"), -1, 640, -200);
	Flow = Graph.Set(Flow, TEXT("NextHeroes"), TEXT("PageVisibility"), -1, 1280, -200);
	FGraphNodeCreator<UK2Node_ExecutionSequence> Node(*BP->UbergraphPages[0]);
	UK2Node_ExecutionSequence* Split = Node.CreateNode();
	Split->NodePosX = 2010;
	Split->NodePosY = -200;
	Node.Finalize();
	Graph.Wire(Flow, Split->FindPin(UEdGraphSchema_K2::PN_Execute));
	for (int32 I = 0; I < Count; ++I)
	{
		if (I >= 2)
		{
			Split->AddInputPin();
		}
		const int32 Y = I * 420;
		const FName Button = Field(TEXT("Pick"), I);
		Graph.Click(Button, TEXT("SelectCard"), I, Y);
		Flow = Graph.Set(Split->GetThenPinGivenIndex(I), Button, TEXT("CardVisibility"), I, 2320, Y);
		Flow = Graph.Set(Flow, Button, TEXT("CardTint"), I, 2960, Y);
		Flow = Graph.Set(Flow, Field(TEXT("Choice"), I), TEXT("CardState"), I, 3600, Y);
		Flow = Graph.Set(Flow, Field(TEXT("Face"), I), TEXT("HeroPortrait"), I, 4240, Y);
		Flow = Graph.Set(Flow, Field(TEXT("Title"), I), TEXT("HeroTitle"), I, 4880, Y);
		Flow = Graph.Set(Flow, Field(TEXT("Role"), I), TEXT("HeroRole"), I, 5520, Y);
		Flow = Graph.Set(Flow, Field(TEXT("Summary"), I), TEXT("HeroSummary"), I, 6160, Y);
		for (int32 J = 0; J < Skills; ++J)
		{
			const int32 Index = I * Skills + J;
			Flow = Graph.Set(Flow, Field(TEXT("Icon"), Index), TEXT("SkillIcon"), Index, 6800 + 640 * J, Y);
		}
	}
	if (!Graph.bValid)
	{
		return TEXT("Selection wiring failed");
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
	FKismetEditorUtilities::CompileBlueprint(BP);
	if (BP->Status == BS_Error || !BP->GeneratedClass)
	{
		return TEXT("Selection graph compile failed");
	}
	FAssetRegistryModule::AssetCreated(BP);
	BP->MarkPackageDirty();
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	const FString File = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
	return UPackage::SavePackage(Package, BP, *File, Args) ? TEXT("Saved WBP_HeroSelect") : TEXT("Selection save failed");
}
