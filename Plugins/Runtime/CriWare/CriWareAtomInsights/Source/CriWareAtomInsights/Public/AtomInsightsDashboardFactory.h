
#pragma once

#include "Containers/Map.h"
#include "Framework/Docking/TabManager.h"
#include "Templates/SharedPointer.h"
#include "Widgets/Docking/SDockTab.h"

#include "AtomInsightsTypes.h"
#include "AtomInsightsToolbarWidgets.h"

#include "Views/DashboardViewFactory.h"
#include "IAtomInsightsDashboardFactory.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace Atom::Insights
{
	class FDashboardFactory : public IDashboardFactory, public TSharedFromThis<FDashboardFactory>
	{
	public:

		FDashboardFactory() = default;
		virtual ~FDashboardFactory() = default;

		TSharedRef<SDockTab> MakeDockTabWidget(const FSpawnTabArgs& Args);

		virtual void RegisterViewFactory(TSharedRef<IDashboardViewFactory> InFactory) override;
		virtual void UnregisterViewFactory(FName InDashboardName) override;
		virtual FAtomRuntimeId GetRuntimeID() const override;

		CRI_API static TSharedRef<SWidget> CreateDocumentationButtonWidget();

	private:

		TSharedRef<SWidget> MakeMenuBarWidget();
		TSharedRef<SWidget> MakeMainToolbarWidget();
		TSharedRef<SWidget> MakeCacheSnapshotButtonWidget();
		TSharedRef<SWidget> MakeBookmarkButtonWidget();

		TSharedPtr<FTabManager::FLayout> GetDefaultTabLayout();

		void RegisterTabSpawners();
		void UnregisterTabSpawners();

#if !WITH_EDITOR
		TSharedRef<SWidget> MakeEnableTracesOverlay();
		TSharedRef<SWidget> MakeEnableTracesButton();
		FReply ToggleAutoEnableAtomTraces();
#endif
		void CreateTraceBookmark();

		TSharedPtr<FAtomInsightsToolbarWidgets> ToolbarWidgets;

		TSharedPtr<FTabManager> DashboardTabManager;
		TSharedPtr<FWorkspaceItem> DashboardWorkspace;
		TSharedPtr<FTabManager::FLayout> TabLayout;

		static constexpr FAtomRuntimeId ActiveRuntimeID = 1; // The default Atom runtime ID in standalone

		int32 BookmarkIndex = 0;

		TMap<FName, TSharedPtr<IDashboardViewFactory>> DashboardViewFactories;
	};
} // namespace

#undef CRI_API
