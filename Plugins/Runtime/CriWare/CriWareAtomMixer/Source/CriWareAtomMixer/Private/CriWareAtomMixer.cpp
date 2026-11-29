#include "Modules/ModuleManager.h"

// This module is deprecated since CriWare 2.6 and no longer does anything: bus routing to a
// mixer endpoint (Atom Craft Mixer2) is now built into CriWareCore, controlled by
// Project Settings > Atom|Sound Renderer > Enable Atom Bus Endpoints. Kept only as an inert
// shell so projects that still have this plugin enabled don't break. Remove in a future release.

DEFINE_LOG_CATEGORY_STATIC(LogCriWareAtomMixerDeprecated, Warning, All);

class FCriWareAtomMixerModule : public IModuleInterface
{
	virtual void StartupModule() override
	{
		UE_LOG(LogCriWareAtomMixerDeprecated, Warning, TEXT("The CriWareAtomMixer plugin is deprecated since CriWare 2.6 and no longer does anything. ")
			TEXT("Its behavior (bus routing to a mixer endpoint, Atom Craft Mixer2) is now built into CriWareCore, controlled by Project Settings > Atom|Sound Renderer > Enable Atom Bus Endpoints. ")
			TEXT("You can disable this plugin in your project's plugin list."));
	}

	virtual void ShutdownModule() override
	{
	}
};

IMPLEMENT_MODULE(FCriWareAtomMixerModule, CriWareAtomMixer)
