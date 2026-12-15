#include "TDLabToolset.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Combat/TDAbility.h"
#include "Defense/TDDefenseTower.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"

namespace
{
	bool SaveHUDAsset(UObject* Asset)
	{
		UPackage* Package = Asset->GetOutermost();
		Asset->MarkPackageDirty();
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		return UPackage::SavePackage(Package, Asset, *File, Args);
	}

	UTexture2D* ImportHUDSprite(const FString& Root, const FString& Name, bool bUpdateExisting)
	{
		const FString Path = Root + Name;
		const bool bExists = FPackageName::DoesPackageExist(Path);
		UTexture2D* Texture = bExists ? LoadObject<UTexture2D>(nullptr, *Path) : nullptr;
		if (bExists && !bUpdateExisting)
		{
			return Texture;
		}
		if ((bExists && !Texture) || (Texture && Texture->GetOutermost()->IsDirty()) || (!bExists && FindPackage(nullptr, *Path)))
		{
			return nullptr;
		}

		const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("ArtSource/UI/HeroHUD") / (Name + TEXT(".png")));
		FImage Image;
		if (!FImageUtils::LoadImage(*File, Image))
		{
			return nullptr;
		}
		Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		if (Texture)
		{
			FImage Previous;
			if (Texture->Source.GetMipImage(Previous, 0) && Previous.SizeX == Image.SizeX && Previous.SizeY == Image.SizeY
				&& Previous.Format == Image.Format && Previous.RawData == Image.RawData)
			{
				return Texture;
			}
			Texture->Modify();
			Texture->PreEditChange(nullptr);
			Texture->Source.Init(Image);
		}
		else
		{
			Texture = Cast<UTexture2D>(FImageUtils::CreateTexture(ETextureClass::TwoD, Image, CreatePackage(*Path),
				Name, RF_Public | RF_Standalone, false));
			if (!Texture)
			{
				return nullptr;
			}
		}
		Texture->CompressionSettings = TC_EditorIcon;
		Texture->LODGroup = TEXTUREGROUP_UI;
		Texture->MipGenSettings = TMGS_NoMipmaps;
		Texture->NeverStream = true;
		Texture->SRGB = true;
		Texture->MaxTextureSize = 256;
		Texture->PostEditChange();
		if (!bExists)
		{
			FAssetRegistryModule::AssetCreated(Texture);
		}
		return SaveHUDAsset(Texture) ? Texture : nullptr;
	}
}

FString UTDLabToolset::ImportHeroHUD(bool bUpdateExisting)
{
	if (GEditor->PlayWorld)
	{
		return TEXT("Stop PIE first");
	}
	TArray<UTexture2D*> Sprites;
	for (const TCHAR* Name : {TEXT("T_Darius_Portrait"), TEXT("T_Darius_Hemorrhage")})
	{
		Sprites.Add(ImportHUDSprite(TEXT("/Game/Darius/Icons/"), Name, bUpdateExisting));
	}
	for (const TCHAR* Slot : {TEXT("Portrait"), TEXT("P"), TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R")})
	{
		const FString Name = FString(TEXT("T_Sineva_")) + Slot;
		Sprites.Add(ImportHUDSprite(TEXT("/Game/Sineva/UI/"), Name, bUpdateExisting));
	}
	FString Result;
	for (UTexture2D* Icon : Sprites)
	{
		if (!Icon)
		{
			return TEXT("Failed after ") + Result;
		}
		Result += FString::Printf(TEXT("%s %dx%d "), *Icon->GetName(), Icon->Source.GetSizeX(), Icon->Source.GetSizeY());
	}
	return Result;
}

FString UTDLabToolset::SetHeroGuide(const FString& Hero, const FString& Title, const FString& Entries)
{
	if (GEditor->PlayWorld || Hero.IsEmpty() || Hero.Contains(TEXT("/")) || Hero.Contains(TEXT(".")))
	{
		return TEXT("Invalid id or PIE active");
	}
	const FString Path = FString::Printf(TEXT("/Game/%s/GAS/BP_Tower_%s"), *Hero, *Hero);
	auto* BP = LoadObject<UBlueprint>(nullptr, *Path);
	if (!BP || !BP->GeneratedClass || !BP->GeneratedClass->IsChildOf<ATDDefenseTower>() || BP->GetOutermost()->IsDirty())
	{
		return TEXT("Unavailable or dirty tower ") + Path;
	}
	auto* CDO = BP->GeneratedClass->GetDefaultObject<ATDDefenseTower>();
	const FString Folder = TEXT("/Game/") + Hero + (Hero == TEXT("Darius") ? TEXT("/Icons/T_") : TEXT("/UI/T_")) + Hero + TEXT("_");
	auto* Portrait = LoadObject<UTexture2D>(nullptr, *(Folder + TEXT("Portrait")));
	TArray<FString> Lines;
	Entries.ParseIntoArray(Lines, TEXT("|"), true);
	if (!Portrait || Lines.Num() != 5)
	{
		return TEXT("Expected portrait and five entries");
	}

	TArray<FTDGrantedSkill> Grants = CDO->GetLoadout();
	TArray<TObjectPtr<UTexture2D>> Icons = CDO->GetSkillIcons();
	Icons.SetNum(Lines.Num());
	const FName Slots[] = {NAME_None, TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R")};
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		const FName Slot = Slots[Index];
		auto* Grant = Grants.FindByPredicate([Slot](const FTDGrantedSkill& Entry)
		{
			const auto* Active = Cast<UTDAbility>(Entry.Ability.GetDefaultObject());
			return Entry.Ability && (Active ? Active->Slot == Slot : Slot.IsNone());
		});
		FString Name;
		FString Body;
		if (!Grant || !Lines[Index].Split(TEXT("~"), &Name, &Body) || Body.IsEmpty() || Name.IsEmpty())
		{
			return TEXT("Bad entry ") + Lines[Index];
		}
		Grant->DisplayName = FText::FromString(Name);
		Grant->Description = FText::FromString(Body);
		if (Slot.IsNone() && Hero == TEXT("Darius"))
		{
			Icons[Index] = LoadObject<UTexture2D>(nullptr, *(Folder + TEXT("Hemorrhage")));
		}
		else if (!Icons[Index])
		{
			Icons[Index] = LoadObject<UTexture2D>(nullptr, *(Folder + (Index == 0 ? FString(TEXT("P")) : Slot.ToString())));
		}
		if (!Icons[Index])
		{
			return TEXT("Missing sprite ") + Slot.ToString();
		}
	}
	if (!CDO->GetHeroName().IsEmpty())
	{
		return TEXT("Existing guide kept for ") + CDO->GetHeroName().ToString();
	}

	CDO->Modify();
	UClass* Class = BP->GeneratedClass;
	*FindFProperty<FArrayProperty>(Class, TEXT("HeroAbilities"))->ContainerPtrToValuePtr<TArray<FTDGrantedSkill>>(CDO) = MoveTemp(Grants);
	*FindFProperty<FArrayProperty>(Class, TEXT("SkillIcons"))->ContainerPtrToValuePtr<TArray<TObjectPtr<UTexture2D>>>(CDO) = MoveTemp(Icons);
	FindFProperty<FTextProperty>(Class, TEXT("HeroName"))->SetPropertyValue_InContainer(CDO, FText::FromString(Title));
	FindFProperty<FObjectProperty>(Class, TEXT("Portrait"))->SetObjectPropertyValue_InContainer(CDO, Portrait);
	CDO->PostEditChange();
	FKismetEditorUtilities::CompileBlueprint(BP);
	if (BP->Status == BS_Error || !SaveHUDAsset(BP))
	{
		return TEXT("Failed to compile or save ") + Path;
	}
	CDO = BP->GeneratedClass->GetDefaultObject<ATDDefenseTower>();
	FString Report = CDO->GetHeroName().ToString() + TEXT(" ") + GetNameSafe(CDO->GetPortrait(false));
	for (const auto& Skill : CDO->GetLoadout())
	{
		Report += TEXT(" ") + Skill.DisplayName.ToString();
	}
	return Report;
}
