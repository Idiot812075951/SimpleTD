using UnrealBuildTool;

public class SimpleTDLabEditor : ModuleRules
{
	public SimpleTDLabEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "UnrealEd",
			"EnhancedInput", "InputCore", "LevelEditor", "ToolsetRegistry", "SimpleTD", "GameplayTags", "GameplayAbilities", "GameplayTasks", "AssetRegistry", "ImageCore", "AnimGraph",
			"AnimGraphRuntime", "AnimationBlueprintLibrary", "BlueprintGraph", "Kismet", "Niagara", "NiagaraCore", "UMG", "UMGEditor", "Slate", "SlateCore", "KismetCompiler" });
	}
}
