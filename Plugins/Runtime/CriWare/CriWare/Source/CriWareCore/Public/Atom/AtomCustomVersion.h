
#pragma once

#include "CoreMinimal.h"
#include "Misc/Guid.h"

// Custom serialization version for all packages containing Atom asset types
struct FAtomCustomVersion
{
	enum Type
	{
		// Before any version changes were made in the plugin
		BeforeCustomVersionWasAdded = 0,

		// Add support for procedural sounds. 
		AddProceduralSoundsSupport = 1,

		// Add mixer playback support.
		AddMixerPlaybackSupport = 2,

		// Add user name from acf data for mixer.
		AddMixerNameSupport = 3,

		// Add submixers to extend Atom buses in mixer.
		AddMixerSubmixSupport = 4,

		// Add output from acf data for mixer.
		AddMixerOutputSupport = 5,

		// Add Atom attenuation shapes support.
		AddAtomAttenuationShapes = 6,

		VersionPlusOne,
		LatestVersion = VersionPlusOne - 1
	};

	// The GUID for this custom version number
	CRIWARECORE_API const static FGuid GUID;

private:
	FAtomCustomVersion() {}
};
