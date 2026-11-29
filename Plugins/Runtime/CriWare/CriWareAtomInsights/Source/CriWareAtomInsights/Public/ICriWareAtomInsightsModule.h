
#pragma once

#include "Modules/ModuleInterface.h"
#include "Templates/SharedPointer.h"
#include "UObject/NameTypes.h"

#include "IAtomInsightsModuleInterface.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

class IAtomInsightsTraceModule;

namespace Atom::Insights
{
	class IDashboardViewFactory;
	class FAtomInsightsCacheManager;
	class FAtomInsightsDetailsSelectionManager;
	class FAtomInsightsTimingViewExtender;
	class FTraceProviderBase;
} // namespace

using FAtomRuntimeId = uint32;

class ICriWareAtomInsightsModule : public IAtomInsightsModuleInterface
{
public:
	virtual void RegisterDashboardViewFactory(TSharedRef<Atom::Insights::IDashboardViewFactory> InDashboardFactory) = 0;
	virtual void UnregisterDashboardViewFactory(FName InName) = 0;

	virtual FAtomRuntimeId GetRuntimeID() const = 0;

	CRI_API virtual IAtomInsightsTraceModule& GetTraceModule() override;

	CRI_API virtual Atom::Insights::FAtomInsightsTimingViewExtender& GetTimingViewExtender() override;

	CRI_API virtual Atom::Insights::FAtomInsightsCacheManager& GetCacheManager() override;

#if WITH_EDITOR
	CRI_API virtual Atom::Insights::FAtomInsightsDetailsSelectionManager& GetDetailsSelectionManager() override;
#endif

	virtual TSharedRef<SDockTab> CreateDashboardTabWidget(const FSpawnTabArgs& Args) = 0;

	static CRI_API bool IsModuleLoaded();

	static CRI_API bool IsLiveSession();

	static CRI_API ICriWareAtomInsightsModule& GetChecked();

#ifdef WITH_EDITOR
	static CRI_API ICriWareAtomInsightsModule& GetEditorChecked();
#endif

	static FName GetName()
	{
		const FLazyName ModuleName = "CriWareAtomInsights";
		return ModuleName.Resolve();
	}
};

#undef CRI_API
