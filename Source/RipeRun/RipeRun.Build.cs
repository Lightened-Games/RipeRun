// Copyright Ripe Run. All Rights Reserved.

using UnrealBuildTool;

public class RipeRun : ModuleRules
{
	public RipeRun(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"UMG",
			"Slate",
			"SlateCore",
			"Niagara",
			"EngineCameras",
			"Json",
			"AnimGraphRuntime",
			"DeveloperSettings"
		});

		// Editor-only helpers used by the content scripts (BlockingVolume brushes, Niagara renderer materials).
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}

		PublicIncludePaths.Add(ModuleDirectory);
	}
}
