#include "TDLabToolset.h"

#include "Debug/TDCombatLab.h"
#include "Editor.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "LevelEditorSubsystem.h"
#include "Misc/PackageName.h"
#include "ToolsetRegistry/UToolsetRegistry.h"

namespace
{
	ATDCombatLab* GetLab()
	{
		return GEditor && GEditor->PlayWorld ? GEditor->PlayWorld->GetAuthGameMode<ATDCombatLab>() : nullptr;
	}
}

FString UTDLabToolset::InspectLab()
{
	UWorld* World = GEditor->GetEditorWorldContext().World();
	ATDCombatLab* Lab = GetLab();
	return FString::Printf(TEXT("%s | %s | %s | %s"),
		*FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath()),
		*GetPathNameSafe(World), *GetNameSafe(World ? World->GetWorldSettings()->DefaultGameMode.Get() : nullptr),
		Lab ? *Lab->Describe() : TEXT("No active lab"));
}

FString UTDLabToolset::CreateLab()
{
	const FString Path(TEXT("/Game/Maps/L_CombatLab"));
	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (!World || GEditor->PlayWorld || World->GetOutermost()->IsDirty() || FPackageName::DoesPackageExist(Path))
	{
		return TEXT("Refused: existing level, unsaved changes or active PIE");
	}
	ULevelEditorSubsystem* Levels = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>();
	if (!Levels || !Levels->NewLevel(Path, false))
	{
		return TEXT("NewLevel failed");
	}
	World = GEditor->GetEditorWorldContext().World();
	AWorldSettings* Settings = World->GetWorldSettings();
	Settings->Modify();
	Settings->DefaultGameMode = ATDCombatLab::StaticClass();
	Settings->MarkPackageDirty();
	return Levels->SaveCurrentLevel() ? InspectLab() : TEXT("Save failed");
}

FString UTDLabToolset::TestInput(const FString& Command)
{
	ATDCombatLab* Lab = GetLab();
	if (!Lab || Command.Len() > 8)
	{
		return TEXT("No lab or invalid command");
	}
	const bool bOK = Lab->RunCommand(FName(*Command));
	return FString(bOK ? TEXT("Accepted ") : TEXT("Rejected ")) + Lab->Describe();
}

class FSimpleTDLabEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		UToolsetRegistry::RegisterToolsetClass(UTDLabToolset::StaticClass());
	}

	virtual void ShutdownModule() override
	{
		UToolsetRegistry::UnregisterToolsetClass(UTDLabToolset::StaticClass());
	}
};

IMPLEMENT_MODULE(FSimpleTDLabEditorModule, SimpleTDLabEditor)
