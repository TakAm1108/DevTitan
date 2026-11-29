// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class CriWareAtomInsightsRuntime : ModuleRules
{
	public CriWareAtomInsightsRuntime(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange
		(
			new string[]
			{
				"Core",
			}
		);	
		
		PrivateDependencyModuleNames.AddRange
		(
			new string[]
			{
				"CriWareCore",
				"CoreUObject",
				"Engine",
				"SlateCore",
			}
		);
	}
}
