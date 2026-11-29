
using UnrealBuildTool;

public class CriWareAtomInsightsEditor : ModuleRules
{
	public CriWareAtomInsightsEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		bool bIsDefaultVersion = (Target.Version.MajorVersion == 5 && Target.Version.MinorVersion >= 7);

		// Engine build, everything is linked
		if (!bIsDefaultVersion && Target.ProjectFile == null)
		{
			// This stops UBT from gathering any source files for this module
			Type = ModuleType.External;
			PublicIncludePaths.Clear();
			PrivateIncludePaths.Clear();
			return;
		}

		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
		
		PublicDependencyModuleNames.AddRange
		(
			new string[]
			{
				"CriWareCore",
				"Core",
			}
		);

		PrivateDependencyModuleNames.AddRange
		(
			new string[]
			{
				"CriWare",
				"CriWareAtomInsights",
				"CriWareAtomWidgets",
				"CriWareAtomWidgetsCore",
				"CoreUObject",
				"DeveloperSettings",
				"Engine",
				"InputCore",
				"OutputLog",
				"PropertyEditor",
				"SignalProcessing",
				"Slate",
				"SlateCore",
				"TraceAnalysis",
				"TraceLog",
				"UnrealEd",
				"WorkspaceMenuStructure",
				"Projects",
				"AudioWidgets",
			}
		);
	}
}
