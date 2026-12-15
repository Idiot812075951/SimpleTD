#pragma once

#include "ToolsetRegistry/ToolsetDefinition.h"
#include "TDLabToolset.generated.h"

/** Local test range for the SimpleTD project. */
UCLASS()
class UTDLabToolset : public UToolsetDefinition
{
	GENERATED_BODY()

public:
	/** Read the current project, level and live test state. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString InspectLab();

	/** Create a montage from a project sequence or inspect the existing montage without overwriting it. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString CreateAbilityMontage(const FString& SequencePath, const FString& MontagePath, float ImpactTime, float RecoveryTime);

	/** Open a saved test map only when no play session or dirty map is present. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString OpenTestMap(const FString& MapPath);

	/** Import the local Darius art pack, assemble the animation graph and create its materials. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString AssembleDarius();

	/** Add the two camera-facing bleed markers to the installed Darius art. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString ImportBleedArt();

	/** Inspect Darius assets, animation lengths, slot and live playback without saving. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString InspectDarius();

	/** Save one clean play viewport frame for review in Saved/Screenshots. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString CaptureLab(const FString& Shot);

	/** Create the new empty test level, refusing to overwrite a level or discard changes. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString CreateLab();

	/** Trigger one test input in PIE: Q, W, E, R, Attack, Auto, Next, Reset. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString TestInput(const FString& Command);

	/** Import the five provided source PNGs into the hero's texture folder without replacing assets. */
	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString ImportSkillIcons();

	/** Inspect saved UI textures and their source dimensions. */
	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString InspectSkillIcons();

	/** Create the defense map and upgrade panel once. Never overwrite an existing map. */
	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString CreateDefense();

	/** Read live tower, skill, enemy and panel state. */
	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString InspectDefense();

	/** Import the original Star Devourers FBXs, sharing one skeleton per body type. */
	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString ImportStarDevourers();

	/** PIE only. Use Bindings to inspect Enhanced Input, Key_Q etc. to inject the mapped action, or a UI button ID. */
	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString TestDefense(const FString& Command);

	/** Import the Yi FBX sources, six UI textures and assemble the demo Blueprints. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString AssembleMasterYi();

	/** Read saved clips and live playback for the Yi stage. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString InspectMasterYi();

	/** Create the isolated Yi stage once, preserving the project's default defense map. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString CreateYiStage();

	/** Preview Attack, P, Q, W, E, R, Idle, T (loop) or V (angle) on the Yi stage. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString PreviewMasterYi(const FString& Command);

	/** Import the Sineva art reel, animated shield and clips from local artist exports. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString AssembleSineva();

	/** Wire shield reactions and the alternate attack into the existing Sineva loadout. */
	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString BindSineva();

	/** Run the focused gameplay + animation regression tests outside PIE. */
	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString TestSineva();

	/** Create an isolated display level without changing project maps or default settings. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString CreateSinevaStage();

	/** Report loaded art and the active stage. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString InspectSineva();

	/** Scrub the art reel in PIE. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString PreviewSineva(int32 Frame, bool bFreeze);

	/** Create a new hero Blueprint using UE property text, or inspect an existing one without overwriting it. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString HeroBlueprint(const FString& AssetPath, const FString& NativeParent, const FString& Defaults);

	/** Select a roster entry for the next PIE session without saving project settings. */
	UFUNCTION(meta=(AICallable), Category="TDLab")
	static FString PreviewRoster(const FString& HeroId);
	/** Import HUD PNGs by texture name. Optionally refresh changed sources without replacing referenced assets. */
	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString ImportHeroHUD(bool bUpdateExisting = false);

	/** Attach localized guide text to a saved tower's granted skills without replacing gameplay settings. */
	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString SetHeroGuide(const FString& Hero, const FString& Title, const FString& Entries);

	/** Upgrade the existing panel in place. */
	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString UpgradeDefenseHUD();

	/** Author the selection widget once, retaining future designer edits. */
	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString BuildHeroSelection();

	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString InspectHeroAxes();

	/** Exercise selection buttons for one local PIE participant. Empty control only reads. */
	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString TestHeroSelection(const FString& Control, int32 ClientIndex);

	/** Dispatch hover/leave on the live UMG button, returning the visible guide card and icon. */
	UFUNCTION(meta=(AICallable), Category="TDDefense")
	static FString InspectSkillTip(int32 Index);
};
