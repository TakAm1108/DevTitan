
#pragma once

#include "Containers/Map.h"
#include "Engine/World.h"
#include "ProfilingDebugging/TraceAuxiliary.h"
#include "Framework/Docking/TabManager.h"
#include "Templates/SharedPointer.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SComboBox.h"

#include "Atom/Atom.h"

#include "AtomInsightsToolbarWidgets.h"
#include "Views/DashboardViewFactory.h"
#include "IAtomInsightsDashboardFactory.h"

class FUICommandList;

namespace Atom::Insights
{
	class FEditorDashboardFactory : public IDashboardFactory, public TSharedFromThis<FEditorDashboardFactory>
	{
		class FSceneViewport;
		class FEditorViewportClient;

	public:

		FEditorDashboardFactory();
		virtual ~FEditorDashboardFactory();

		TSharedRef<SDockTab> MakeDockTabWidget(const FSpawnTabArgs& Args);

		virtual void RegisterViewFactory(TSharedRef<IDashboardViewFactory> InFactory) override;
		virtual void UnregisterViewFactory(FName InDashboardName) override;
		virtual FAtomRuntimeId GetRuntimeID() const override;

		DECLARE_MULTICAST_DELEGATE(FOnActiveAtomRuntimeChanged);
		FOnActiveAtomRuntimeChanged OnActiveAtomRuntimeChanged;

	private:

		void OnWorldRegisteredToAtomRuntime(const UWorld* InWorld, FAtomRuntimeId InRuntimeID);
		void OnWorldUnregisteredFromAtomRuntime(const UWorld* InWorld, FAtomRuntimeId InRuntimeID);
	
		void OnRuntimeCreated(FAtomRuntimeId InRuntimeID);
		void OnRuntimeDestroyed(FAtomRuntimeId InRuntimeID);
		
		void OnTraceStarted(FTraceAuxiliary::EConnectionType InTraceType, const FString& InTraceDestination);
		void CreateTraceBookmark();

		void OnPIEStarted(bool bSimulating);
		void OnPIEStopped(bool bSimulating);

		void OnOnlyTraceAtomChannelsPropertyChanged(const bool bInOnlyTraceAtomChannels);
		bool ShouldOnlyTraceAtomChannels() const;

		void RefreshRuntimeSelector();
		void ResetDelegates();

		void BindCommands();

		TSharedRef<SWidget> MakeMenuBarWidget();
		TSharedRef<SWidget> MakeMainToolbarWidget();

		TSharedRef<SWidget> MakeTraceModeButton(const ETraceMode InTraceButtonMode);

		TSharedRef<SWidget> MakeEnableTracesOverlay();
		TSharedRef<SWidget> MakeEnableTracesButton();
		FReply OnEnableTracesClicked();

		TSharedRef<SWidget> CreateEditorPreferencesButtonWidget();

		void SetActiveRuntimeID(const FAtomRuntimeId InRuntimeID);
		void InitDelegates();
		TSharedRef<FTabManager::FLayout> GetDefaultTabLayout();

		void RegisterTabSpawners();
		void UnregisterTabSpawners();

		TSharedRef<FTabManager::FLayout> LoadLayoutFromConfig();
		void SaveLayoutToConfig();

		FDelegateHandle OnWorldRegisteredToAtomRuntimeHandle;
		FDelegateHandle OnWorldUnregisteredFromAtomRuntimeHandle;

		FDelegateHandle OnRuntimeCreatedHandle;
		FDelegateHandle OnRuntimeDestroyedHandle;

		FDelegateHandle OnTraceStartedHandle;
		FDelegateHandle OnOnlyTraceAtomChannelsPropertyChangedHandle;

		FDelegateHandle OnPIEStartedHandle;
		FDelegateHandle OnPIEStoppedHandle;

		bool bIsLayoutReseting = false;

		TSharedPtr<FTabManager> DashboardTabManager;
		TSharedPtr<FWorkspaceItem> DashboardWorkspace;

		TSharedPtr<FUICommandList> CommandList;

		TSharedPtr<FAtomInsightsToolbarWidgets> ToolbarWidgets;

		TArray<TSharedPtr<FAtomRuntimeId>>  AtomRuntimeIDs;
		TSharedPtr<SComboBox<TSharedPtr<FAtomRuntimeId>>> AtomRuntimeComboBox;

		FAtomRuntimeId ActiveRuntimeID = INDEX_NONE;
		int32 BookmarkIndex = 0;

		TMap<FName, TSharedPtr<IDashboardViewFactory>> DashboardViewFactories;
	};
} // namespace
