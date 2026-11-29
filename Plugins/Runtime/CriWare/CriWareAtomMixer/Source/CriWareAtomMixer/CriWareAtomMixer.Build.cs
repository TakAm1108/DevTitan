using UnrealBuildTool;

// Deprecated since 2.6 - kept only as an inert shell (logs a warning on startup)
// so projects that still have this plugin enabled don't break. Remove in a future release.
public class CriWareAtomMixer : ModuleRules
{
	public CriWareAtomMixer(ReadOnlyTargetRules Target) : base(Target)
	{
		PublicDependencyModuleNames.AddRange(
			new string[] {
				"Core",
				"CoreUObject",
				"Engine",
			}
		);
	}
}
