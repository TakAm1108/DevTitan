
#pragma once 

#include "Framework/Docking/TabManager.h"
#include "Insights/IUnrealInsightsModule.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "Widgets/Docking/SDockTab.h"

#include "Views/DashboardViewFactory.h"
#include "AtomInsightsDashboardFactory.h"
#include "AtomInsightsTraceModule.h"
#include "AtomInsightsTimingViewExtender.h"
#include "ICriWareAtomInsightsModule.h"

#if WITH_EDITOR
#include "AtomInsightsDetailsSelectionManager.h"
#endif // WITH_EDITOR

#if !WITH_EDITOR
namespace Atom::Insights
{
	class FAtomInsightsComponent;
}
#endif // !WITH_EDITOR

class FCriWareAtomInsightsModule final : public ICriWareAtomInsightsModule
{
public:
	FCriWareAtomInsightsModule() = default;
	virtual ~FCriWareAtomInsightsModule() = default;

	FCriWareAtomInsightsModule(const FCriWareAtomInsightsModule&) = delete;
	FCriWareAtomInsightsModule& operator=(const FCriWareAtomInsightsModule&) = delete;
	FCriWareAtomInsightsModule(FCriWareAtomInsightsModule&&) = delete;
	FCriWareAtomInsightsModule& operator=(FCriWareAtomInsightsModule&&) = delete;

	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
	virtual void RegisterDashboardViewFactory(TSharedRef<Atom::Insights::IDashboardViewFactory> InDashboardFactory) override;
	virtual void UnregisterDashboardViewFactory(FName InName) override;
	virtual FAtomRuntimeId GetRuntimeID() const override;

	static FCriWareAtomInsightsModule& GetChecked();
	static FCriWareAtomInsightsModule* GetModulePtr();
	virtual IAtomInsightsTraceModule& GetTraceModule();

	virtual class Atom::Insights::FAtomInsightsCacheManager& GetCacheManager() override;

#if WITH_EDITOR
	virtual Atom::Insights::FAtomInsightsDetailsSelectionManager& GetDetailsSelectionManager() override;
#endif // WITH_EDITOR

#if !WITH_EDITOR
	TSharedPtr<Atom::Insights::FAtomInsightsComponent> GetAtomInsightsComponent() { return AtomInsightsComponent; };
#endif // !WITH_EDITOR

	virtual Atom::Insights::FAtomInsightsTimingViewExtender& GetTimingViewExtender() override { return AtomInsightsTimingViewExtender; };
	const Atom::Insights::FAtomInsightsTimingViewExtender& GetTimingViewExtender() const { return AtomInsightsTimingViewExtender; };

	TSharedRef<Atom::Insights::FDashboardFactory> GetDashboardFactory();
	const TSharedRef<Atom::Insights::FDashboardFactory> GetDashboardFactory() const;

	virtual TSharedRef<SDockTab> CreateDashboardTabWidget(const FSpawnTabArgs& Args);

private:
	TSharedPtr<Atom::Insights::FDashboardFactory> DashboardFactory;
	TUniquePtr<Atom::Insights::FTraceModule> TraceModule;
	TUniquePtr<class Atom::Insights::FAtomInsightsCacheManager> CacheManager;

#if WITH_EDITOR
	Atom::Insights::FAtomInsightsDetailsSelectionManager DetailsSelectionManager;
#endif // WITH_EDITOR

#if !WITH_EDITOR
	TSharedPtr<Atom::Insights::FAtomInsightsComponent> AtomInsightsComponent;
#endif // !WITH_EDITOR

	Atom::Insights::FAtomInsightsTimingViewExtender AtomInsightsTimingViewExtender;
};
