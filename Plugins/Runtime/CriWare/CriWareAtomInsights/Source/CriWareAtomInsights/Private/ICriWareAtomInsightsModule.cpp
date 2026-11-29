
#include "ICriWareAtomInsightsModule.h"

#include "CriWareAtomInsightsModule.h"
#include "Modules/ModuleManager.h"

#if !WITH_EDITOR
#include "AtomInsightsComponent.h"
#endif // !WITH_EDITOR

IAtomInsightsTraceModule& ICriWareAtomInsightsModule::GetTraceModule()
{
	ICriWareAtomInsightsModule& AtomInsightsModule = static_cast<ICriWareAtomInsightsModule&>(FCriWareAtomInsightsModule::GetChecked());
	return AtomInsightsModule.GetTraceModule();
}

Atom::Insights::FAtomInsightsTimingViewExtender& ICriWareAtomInsightsModule::GetTimingViewExtender()
{
	return FCriWareAtomInsightsModule::GetChecked().GetTimingViewExtender();
}

Atom::Insights::FAtomInsightsCacheManager& ICriWareAtomInsightsModule::GetCacheManager()
{
	ICriWareAtomInsightsModule& AtomInsightsModule = static_cast<ICriWareAtomInsightsModule&>(FCriWareAtomInsightsModule::GetChecked());
	return AtomInsightsModule.GetCacheManager();
}

#if WITH_EDITOR
Atom::Insights::FAtomInsightsDetailsSelectionManager& ICriWareAtomInsightsModule::GetDetailsSelectionManager()
{
	ICriWareAtomInsightsModule& AtomInsightsModule = static_cast<ICriWareAtomInsightsModule&>(FCriWareAtomInsightsModule::GetChecked());
	return AtomInsightsModule.GetDetailsSelectionManager();
}
#endif // WITH_EDITOR

bool ICriWareAtomInsightsModule::IsModuleLoaded()
{
	return FModuleManager::Get().IsModuleLoaded(ICriWareAtomInsightsModule::GetName());
}

bool ICriWareAtomInsightsModule::IsLiveSession()
{
	if (FCriWareAtomInsightsModule* const ModulePtr = FCriWareAtomInsightsModule::GetModulePtr())
	{
#if WITH_EDITOR
		const IAtomInsightsTraceModule& TraceModule = ModulePtr->GetTraceModule();
		return TraceModule.IsTraceAnalysisActive();
#else
		const TSharedPtr<Atom::Insights::FAtomInsightsComponent> Component = ModulePtr->GetAtomInsightsComponent();
		return Component.IsValid() && Component->GetIsLiveSession();
#endif // WITH_EDITOR
	}

	return false;
}

ICriWareAtomInsightsModule& ICriWareAtomInsightsModule::GetChecked()
{
	return static_cast<ICriWareAtomInsightsModule&>(FCriWareAtomInsightsModule::GetChecked());
}

#ifdef WITH_EDITOR
ICriWareAtomInsightsModule& ICriWareAtomInsightsModule::GetEditorChecked()
{
	return static_cast<ICriWareAtomInsightsModule&>(FModuleManager::GetModuleChecked<ICriWareAtomInsightsModule>("CriWareAtomInsightsEditor"));
}
#endif
