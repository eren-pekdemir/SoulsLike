// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class SoulsLike : ModuleRules
{
	public SoulsLike(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		
		PublicIncludePaths.Add(ModuleDirectory);
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayAbilities", "GameplayTags", "GameplayTasks", "MotionWarping", "Niagara", "DeveloperSettings",
			"AIModule", "NavigationSystem", "StateTreeModule", "GameplayStateTreeModule"});

		PrivateDependencyModuleNames.AddRange(new string[] { "AnimGraphRuntime", "UMG", "Slate", "SlateCore" });
	}
}
