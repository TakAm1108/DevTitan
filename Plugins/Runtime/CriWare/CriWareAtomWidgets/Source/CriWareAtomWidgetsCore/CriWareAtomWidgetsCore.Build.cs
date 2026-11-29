
using UnrealBuildTool;

public class CriWareAtomWidgetsCore : ModuleRules
{
	public CriWareAtomWidgetsCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"CoreUObject",
				"InputCore",
				"Slate",
				"SlateCore",
				"Projects",
			}
		);
	}
}
