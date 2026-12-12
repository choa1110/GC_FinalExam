// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class finalexam_bjh : ModuleRules
{
	public finalexam_bjh(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate"
		});

		PrivateDependencyModuleNames.Add("AnimationCore");

		PublicIncludePaths.AddRange(new string[] {
			"finalexam_bjh",
			"finalexam_bjh/Variant_Platforming",
			"finalexam_bjh/Variant_Platforming/Animation",
			"finalexam_bjh/Variant_Combat",
			"finalexam_bjh/Variant_Combat/AI",
			"finalexam_bjh/Variant_Combat/Animation",
			"finalexam_bjh/Variant_Combat/Gameplay",
			"finalexam_bjh/Variant_Combat/Interfaces",
			"finalexam_bjh/Variant_Combat/UI",
			"finalexam_bjh/Variant_SideScrolling",
			"finalexam_bjh/Variant_SideScrolling/AI",
			"finalexam_bjh/Variant_SideScrolling/Gameplay",
			"finalexam_bjh/Variant_SideScrolling/Interfaces",
			"finalexam_bjh/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
