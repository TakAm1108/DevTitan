
#pragma once

#include "Modules/ModuleManager.h"

#define UE_API PLUGIN_NAME_API

/**
 * Module entry point for this Atom Insights plugin.
 * StartupModule registers the dashboard view factory with Atom Insights,
 * which creates the tab in the Atom Insights dashboard.
 * ShutdownModule unregisters it on plugin teardown.
 */
class FPLUGIN_NAMEModule : public IModuleInterface
{
public:
	UE_API virtual void StartupModule() override;
	UE_API virtual void ShutdownModule() override;
};

#undef UE_API
