
#include "PLUGIN_NAMEModule.h"

#include "ICriWareAtomInsightsModule.h"
#include "Views/ObjectDashboardViewFactory.h"

#if WITH_EDITOR
#include "ICriWareAtomInsightsEditorModule.h"
#endif // WITH_EDITOR

void FPLUGIN_NAMEModule::StartupModule()
{
	if (!IsRunningCommandlet())
	{
#if WITH_EDITOR
		ICriWareAtomInsightsEditorModule& AtomInsightsModule = ICriWareAtomInsightsEditorModule::GetChecked();
#else
		ICriWareAtomInsightsModule& AtomInsightsModule = ICriWareAtomInsightsModule::GetChecked();
#endif // WITH_EDITOR

		AtomInsightsModule.RegisterDashboardViewFactory(MakeShared<PLUGIN_NAME::FObjectDashboardViewFactory>());
	}
}

void FPLUGIN_NAMEModule::ShutdownModule()
{
	if (!IsRunningCommandlet())
	{
#if WITH_EDITOR
		if (!ICriWareAtomInsightsEditorModule::IsModuleLoaded())
		{
			return;
		}

		ICriWareAtomInsightsEditorModule& AtomInsightsModule = ICriWareAtomInsightsEditorModule::GetChecked();
#else
		if (!ICriWareAtomInsightsModule::IsModuleLoaded())
		{
			return;
		}

		ICriWareAtomInsightsModule& AtomInsightsModule = ICriWareAtomInsightsModule::GetChecked();
#endif // WITH_EDITOR

		AtomInsightsModule.UnregisterDashboardViewFactory(PLUGIN_NAME::ObjectDashboardViewFactoryName);
	}
}

IMPLEMENT_MODULE(FPLUGIN_NAMEModule, PLUGIN_NAME);
