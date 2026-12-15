#include "TDLabToolset.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "AnimationBlueprintLibrary.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Combat/TDAnimNotify_AbilityEvent.h"
#include "Editor.h"
#include "Factories/AnimMontageFactory.h"
#include "LevelEditorSubsystem.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

namespace
{
	FString DescribeMontage(const UAnimMontage& Montage)
	{
		FString Result = FString::Printf(TEXT("%s length=%.3f dirty=%d"), *Montage.GetPathName(),
			Montage.GetPlayLength(), Montage.GetOutermost()->IsDirty());
		for (const FAnimNotifyEvent& Event : Montage.Notifies)
		{
			if (const UTDAnimNotify_AbilityEvent* Notify = Cast<UTDAnimNotify_AbilityEvent>(Event.Notify))
			{
				Result += FString::Printf(TEXT(" %s=%.4f branch=%d server=%d"), *Notify->EventTag.ToString(),
					Event.GetTime(), Event.MontageTickType == EMontageNotifyTickType::BranchingPoint, Event.bTriggerOnDedicatedServer);
			}
		}
		return Result;
	}

	bool AddTimingEvent(UAnimMontage& Montage, FName Track, FGameplayTag Tag, float Seconds)
	{
		UTDAnimNotify_AbilityEvent* Notify = NewObject<UTDAnimNotify_AbilityEvent>(&Montage, NAME_None, RF_Transactional);
		Notify->EventTag = Tag;
		UAnimationBlueprintLibrary::AddAnimationNotifyEventObject(&Montage, Seconds, Notify, Track);
		for (FAnimNotifyEvent& Event : Montage.Notifies)
		{
			if (Event.Notify == Notify)
			{
				Event.MontageTickType = EMontageNotifyTickType::BranchingPoint;
				Event.bTriggerOnDedicatedServer = true;
				return true;
			}
		}
		return false;
	}
}

FString UTDLabToolset::CreateAbilityMontage(const FString& SequencePath, const FString& MontagePath,
	float ImpactTime, float RecoveryTime)
{
	if (GEditor->PlayWorld || !SequencePath.StartsWith(TEXT("/Game/")) || !MontagePath.StartsWith(TEXT("/Game/")) ||
		!FPackageName::IsValidLongPackageName(SequencePath) || !FPackageName::IsValidLongPackageName(MontagePath))
	{
		return TEXT("Expected two /Game package paths outside PIE");
	}
	if (FPackageName::DoesPackageExist(MontagePath) || FindPackage(nullptr, *MontagePath))
	{
		const UAnimMontage* Existing = LoadObject<UAnimMontage>(nullptr, *MontagePath);
		return Existing ? DescribeMontage(*Existing) : TEXT("Path already occupied");
	}
	UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, *SequencePath);
	if (!Sequence || !Sequence->GetSkeleton() || !(ImpactTime > 0.f && ImpactTime < RecoveryTime &&
		RecoveryTime < Sequence->GetPlayLength()))
	{
		return TEXT("Invalid sequence or timing");
	}

	UAnimMontageFactory* Factory = NewObject<UAnimMontageFactory>();
	Factory->SourceAnimation = Sequence;
	UPackage* Package = CreatePackage(*MontagePath);
	const FName Name(*FPackageName::GetShortName(MontagePath));
	UFactory* BaseFactory = Factory;
	UAnimMontage* Montage = Cast<UAnimMontage>(BaseFactory->FactoryCreateNew(UAnimMontage::StaticClass(), Package,
		Name, RF_Public | RF_Standalone | RF_Transactional, nullptr, GWarn));
	if (!Montage)
	{
		return TEXT("Montage creation failed");
	}
	Montage->BlendIn.SetBlendTime(.035f);
	Montage->BlendOut.SetBlendTime(.065f);
	const FName Track(TEXT("Ability"));
	UAnimationBlueprintLibrary::AddAnimationNotifyTrack(Montage, Track);
	if (!AddTimingEvent(*Montage, Track, TDAbilityEvent::Impact, ImpactTime) ||
		!AddTimingEvent(*Montage, Track, TDAbilityEvent::RecoveryEnd, RecoveryTime))
	{
		return TEXT("Could not author notify track");
	}
	Montage->PostEditChange();
	Montage->RefreshCacheData();
	FAssetRegistryModule::AssetCreated(Montage);
	Montage->MarkPackageDirty();
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	const FString Filename = FPackageName::LongPackageNameToFilename(MontagePath, FPackageName::GetAssetPackageExtension());
	return UPackage::SavePackage(Package, Montage, *Filename, Args) ? DescribeMontage(*Montage) : TEXT("Save failed");
}

FString UTDLabToolset::OpenTestMap(const FString& MapPath)
{
	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (!World || GEditor->PlayWorld || World->GetOutermost()->IsDirty() ||
		!MapPath.StartsWith(TEXT("/Game/Maps/")) || !FPackageName::IsValidLongPackageName(MapPath) ||
		!FPackageName::DoesPackageExist(MapPath))
	{
		return TEXT("Blocked by PIE, unsaved map or invalid level");
	}
	ULevelEditorSubsystem* Levels = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>();
	return Levels && Levels->LoadLevel(MapPath) ? InspectLab() : TEXT("Load failed");
}
