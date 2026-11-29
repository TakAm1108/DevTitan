
#pragma once 

#include "Features/IPluginsEditorFeature.h"
#include "Framework/Docking/TabManager.h"
#include "Templates/SharedPointer.h"
#include "Widgets/Docking/SDockTab.h"

#include "IAtomInsightsTraceModule.h"
#include "Views/DashboardViewFactory.h"
#include "Views/VirtualLoopsDebugDraw.h"

#include "AtomInsightsEditorDashboardFactory.h"
#include "ICriWareAtomInsightsEditorModule.h"

#if WITH_EDITOR
#include "AtomInsightsDetailsSelectionManager.h"
#endif // WITH_EDITOR

class FCriWareAtomInsightsEditorModule final : public ICriWareAtomInsightsEditorModule
{
public:
	FCriWareAtomInsightsEditorModule() = default;
	virtual ~FCriWareAtomInsightsEditorModule() = default;

	FCriWareAtomInsightsEditorModule(const FCriWareAtomInsightsEditorModule&) = delete;
	FCriWareAtomInsightsEditorModule& operator=(const FCriWareAtomInsightsEditorModule&) = delete;
	FCriWareAtomInsightsEditorModule(FCriWareAtomInsightsEditorModule&&) = delete;
	FCriWareAtomInsightsEditorModule& operator=(FCriWareAtomInsightsEditorModule&&) = delete;

	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
	virtual void RegisterDashboardViewFactory(TSharedRef<Atom::Insights::IDashboardViewFactory> InDashboardFactory) override;
	virtual void UnregisterDashboardViewFactory(FName InName) override;
	virtual FAtomRuntimeId GetRuntimeID() const override;

	TSharedRef<Atom::Insights::FEditorDashboardFactory> GetDashboardFactory();
	const TSharedRef<Atom::Insights::FEditorDashboardFactory> GetDashboardFactory() const;

	static bool IsModuleLoaded();
	static FCriWareAtomInsightsEditorModule& GetChecked();
	virtual IAtomInsightsTraceModule& GetTraceModule() override;

	virtual Atom::Insights::FAtomInsightsTimingViewExtender& GetTimingViewExtender() override;

	virtual Atom::Insights::FAtomInsightsCacheManager& GetCacheManager() override;

#if WITH_EDITOR
	virtual Atom::Insights::FAtomInsightsDetailsSelectionManager& GetDetailsSelectionManager() override;
#endif // WITH_EDITOR

private:
	void RegisterMenus();
	virtual TSharedRef<SDockTab> CreateDashboardTabWidget(const FSpawnTabArgs& Args);

	void OnModularFeatureRegistered(const FName& Name, IModularFeature* ModularFeature);
	void OnModularFeatureUnregistered(const FName& Name, IModularFeature* ModularFeature);

	inline static const FName AtomInsightsEditorModuleName = "CriWareAtomInsightsEditor";

	TSharedPtr<Atom::Insights::FEditorDashboardFactory> DashboardFactory;
	Atom::Insights::FVirtualLoopsDebugDraw VirtualLoopsDebugDraw;

	TSharedPtr<FPluginTemplateDescription> AtomInsightsPluginTemplateDescription;
};
