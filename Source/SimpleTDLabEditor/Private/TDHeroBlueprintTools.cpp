#include "TDLabToolset.h"

#include "Abilities/GameplayAbility.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Defense/TDDefenseTower.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "GameplayEffect.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/StringOutputDevice.h"
#include "HAL/IConsoleManager.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"

FString UTDLabToolset::HeroBlueprint(const FString& AssetPath, const FString& NativeParent, const FString& Defaults)
{
	if (GEditor->PlayWorld || !AssetPath.StartsWith(TEXT("/Game/")) || !AssetPath.Contains(TEXT("/GAS/")) ||
		!FPackageName::IsValidLongPackageName(AssetPath) || !NativeParent.StartsWith(TEXT("TD")))
	{
		return TEXT("Invalid GAS path, parent or PIE active");
	}
	UClass* Parent = FindObject<UClass>(nullptr, *(TEXT("/Script/SimpleTD.") + NativeParent));
	if (!Parent || (!Parent->IsChildOf<UGameplayAbility>() && !Parent->IsChildOf<UGameplayEffect>() &&
		!Parent->IsChildOf<ATDDefenseTower>()))
	{
		return TEXT("Invalid hero parent ") + NativeParent;
	}

	TArray<FString> Entries;
	Defaults.ParseIntoArray(Entries, TEXT("|"), true);
	TArray<FProperty*> Fields;
	TArray<FString> Values;
	for (const FString& Entry : Entries)
	{
		FString Key, Value;
		if (!Entry.Split(TEXT("="), &Key, &Value))
		{
			return TEXT("Bad property syntax ") + Entry;
		}
		FProperty* Field = Parent->FindPropertyByName(*Key);
		if (!Field || !Field->HasAnyPropertyFlags(CPF_Edit) || Field->HasAnyPropertyFlags(CPF_Config | CPF_Transient))
		{
			return TEXT("Invalid default ") + Key;
		}
		Fields.Add(Field);
		Values.Add(Value);
	}

	const bool bExisting = FPackageName::DoesPackageExist(AssetPath);
	UBlueprint* BP = nullptr;
	if (bExisting)
	{
		BP = LoadObject<UBlueprint>(nullptr, *AssetPath);
	}
	else
	{
		if (FindPackage(nullptr, *AssetPath) || !FKismetEditorUtilities::CanCreateBlueprintOfClass(Parent))
		{
			return TEXT("Path occupied or class is not blueprintable");
		}
		// Validate property import on an isolated copy of each value before creating a package.
		for (int32 Index = 0; Index < Fields.Num(); ++Index)
		{
			FProperty* Field = Fields[Index];
			FStringOutputDevice Errors;
			void* Data = FMemory::Malloc(Field->GetSize(), Field->GetMinAlignment());
			Field->InitializeValue(Data);
			const TCHAR* End = Field->ImportText_Direct(*Values[Index], Data, Parent->GetDefaultObject(), PPF_None, &Errors);
			Field->DestroyValue(Data);
			FMemory::Free(Data);
			if (!End || *End != 0 || !Errors.IsEmpty())
			{
				return TEXT("Invalid value ") + Field->GetName() + TEXT(" ") + Errors;
			}
		}
		BP = FKismetEditorUtilities::CreateBlueprint(Parent, CreatePackage(*AssetPath),
			FName(*FPackageName::GetShortName(AssetPath)), BPTYPE_Normal, UBlueprint::StaticClass(),
			UBlueprintGeneratedClass::StaticClass());
	}
	if (!BP || !BP->GeneratedClass || BP->ParentClass != Parent || BP->Status == BS_Error)
	{
		return TEXT("Missing or incompatible Blueprint");
	}
	UObject* CDO = BP->GeneratedClass->GetDefaultObject();
	if (!bExisting)
	{
		CDO->Modify();
		for (int32 Index = 0; Index < Fields.Num(); ++Index)
		{
			FProperty* Field = Fields[Index];
			if (!Field->ImportText_Direct(*Values[Index], Field->ContainerPtrToValuePtr<void>(CDO), CDO, PPF_None))
			{
				return TEXT("Import failed ") + Field->GetName();
			}
		}
		CDO->PostEditChange();
		FKismetEditorUtilities::CompileBlueprint(BP);
		if (!BP->GeneratedClass || BP->Status == BS_Error)
		{
			return TEXT("Compilation failed ") + AssetPath;
		}
		CDO = BP->GeneratedClass->GetDefaultObject();
		FAssetRegistryModule::AssetCreated(BP);
		BP->MarkPackageDirty();
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		const FString File = FPackageName::LongPackageNameToFilename(AssetPath, FPackageName::GetAssetPackageExtension());
		if (!UPackage::SavePackage(BP->GetOutermost(), BP, *File, Args))
		{
			return TEXT("Save failed ") + AssetPath;
		}
	}
	FString Report = FString(bExisting ? TEXT("Read ") : TEXT("Saved ")) + BP->GetName();
	for (FProperty* Field : Fields)
	{
		FString Value;
		Field->ExportText_InContainer(0, Value, CDO, nullptr, CDO, PPF_None);
		Report += TEXT(" ") + Field->GetName() + TEXT("=") + Value;
	}
	return Report;
}

FString UTDLabToolset::PreviewRoster(const FString& HeroId)
{
	if (GEditor->PlayWorld || HeroId.Contains(TEXT("?")) || HeroId.Contains(TEXT("=")))
	{
		return TEXT("PIE active or invalid id");
	}
	auto* Preview = IConsoleManager::Get().FindConsoleVariable(TEXT("SimpleTD.PIEHero"));
	if (!Preview)
	{
		return TEXT("Missing PIE hero selector");
	}
	static const FString Original = Preview->GetString();
	Preview->Set(HeroId.IsEmpty() ? *Original : *HeroId, ECVF_SetByConsole);
	return Preview->GetString();
}
