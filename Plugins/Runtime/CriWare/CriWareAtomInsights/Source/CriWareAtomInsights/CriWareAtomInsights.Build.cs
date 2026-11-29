
using System.Data;
using UnrealBuildTool;

public class CriWareAtomInsights : ModuleRules
{
	public CriWareAtomInsights(ReadOnlyTargetRules Target) : base(Target)
	{
		bool bIsDefaultVersion = (Target.Version.MajorVersion == 5 && Target.Version.MinorVersion >= 7);

		if (!bIsDefaultVersion)
		{
			throw new BuildException("warning : CriWareAtomInsights requires Unreal Engine 5.7 or later. Please change the PluginName from 'CriWareAtomInsights' to 'CriWareAtomInsightsLegacy' in your .uproject file.");
        }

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
				"Core",
				"CriWareAtomWidgetsCore",
				"RewindDebuggerRuntimeInterface",
				"TraceInsights",
				"TraceServices",
				"ToolWidgets",
			}
		);
		
		PrivateDependencyModuleNames.AddRange
		(
			new string[]
			{
				"BuildSettings",
				"CoreUObject",
				"DeveloperSettings",
				"InputCore",
				"OutputLog",
				"SessionServices",
				"Slate",
				"SlateCore",
				"Sockets",
				"TraceAnalysis",
				"TraceLog",
				"ToolMenus",
				"SignalProcessing",
				"Projects",
			}
		);

		if (Target.bCompileAgainstEngine)
		{
			PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"CriWare",
				"CriWareCore",
				"CriWareAtomWidgets",
				"AudioWidgets",
				"AudioWidgetsCore",
			});
		}

		if (Target.Type == TargetType.Editor)
		{
			PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Engine",
				"UnrealEd",
			});
		}

	}
}
