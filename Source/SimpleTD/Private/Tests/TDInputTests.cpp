#include "TDInputAction.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InputMappingContext.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTDInputContexts, "SimpleTD.Combat.Input.MappingContexts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTDInputContexts::RunTest(const FString& Parameters)
{
	// Check command coverage independently of the specific keys chosen by the designer.
	const auto CheckContext = [this](const TCHAR* Section, const TArray<FName>& Required)
	{
		FString Path;
		if (!TestTrue(Section, GConfig->GetString(Section, TEXT("InputContext"), Path, GGameIni)))
		{
			return;
		}
		const UInputMappingContext* Mapping = LoadObject<UInputMappingContext>(nullptr, *Path);
		if (!TestNotNull(Path, Mapping))
		{
			return;
		}

		TSet<FKey> Keys;
		TSet<FName> Commands;
		for (const FEnhancedActionKeyMapping& Row : Mapping->GetMappings())
		{
			const auto* Action = Cast<UTDInputAction>(Row.Action.Get());
			if (!TestNotNull(Path + TEXT(" requires a TD input action"), Action))
			{
				continue;
			}
			TestTrue(Path + TEXT(" has a valid key"), Row.Key.IsValid());
			TestFalse(Path + TEXT(" duplicate key ") + Row.Key.ToString(), Keys.Contains(Row.Key));
			TestEqual(Action->GetName(), Action->ValueType, EInputActionValueType::Boolean);
			TestFalse(Action->GetName() + TEXT(" requires a command"), Action->Command.IsNone());
			Keys.Add(Row.Key);
			Commands.Add(Action->Command);
		}
		for (FName Command : Required)
		{
			TestTrue(Path + TEXT(" missing ") + Command.ToString(), Commands.Contains(Command));
		}
	};

	CheckContext(TEXT("/Script/SimpleTD.TDDefenseController"),
		{ TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R"), TEXT("Attack"), TEXT("ToggleAttack"), TEXT("Restart") });
	CheckContext(TEXT("/Script/SimpleTD.TDCombatLab"),
		{ TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R"), TEXT("Attack"), TEXT("Auto"), TEXT("Next"),
		  TEXT("Reset") });
	CheckContext(TEXT("/Script/SimpleTD.TDMasterYiFigure"),
		{ TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R"), TEXT("Attack"), TEXT("P"), TEXT("V"),
		  TEXT("T"), TEXT("Idle") });
	CheckContext(TEXT("/Script/SimpleTD.TDSinevaCamera"),
		{ TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R"), TEXT("Attack"), TEXT("P"), TEXT("NextView"),
		  TEXT("Pause"), TEXT("Preview"), TEXT("Grapple"), TEXT("Grenade"), TEXT("Counter"), TEXT("Hold"), TEXT("ShieldAttack") });
	return true;
}

#endif
