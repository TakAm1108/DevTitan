
#include "CriWareAtomInsightsRuntimeModule.h"

#include "Modules/ModuleManager.h"

namespace Atom::Insights
{
	void FCriWareAtomInsightsRuntimeModule::StartupModule()
	{
	}

	void FCriWareAtomInsightsRuntimeModule::ShutdownModule()
	{
	}

} // namespace

IMPLEMENT_MODULE(Atom::Insights::FCriWareAtomInsightsRuntimeModule, CriWareAtomInsightsRuntime)
