
#pragma once


#include "Delegates/Delegate.h"

#include "Settings/AtomSoundDashboardSettings.h"
#include "Settings/AtomVisibleColumnsSettingsMenu.h"
#include "Views/SoundPlotsWidgetView.h"
#include "Views/TreeDashboardViewFactory.h"

#include "Filters/GenericFilter.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

class FUICommandList;

namespace Atom::Insights
{
	class FSoundDashboardEntry;

	enum class ESoundDashboardFilterFlags : uint32
	{
		None = 0,
		SoundCue = 1 << 0,
		SoundWave = 1 << 1,
		ExternalSource = 1 << 2,
		ProceduralSource = 1 << 3,
		Pinned = 1 << 4
	};

	ENUM_CLASS_FLAGS(ESoundDashboardFilterFlags);

#if WITH_EDITOR
	enum class EMuteSoloMode : uint8
	{
		Mute,
		Solo
	};
#endif // WITH_EDITOR

	class FSoundDashboardFilter : public FGenericFilter<ESoundDashboardFilterFlags>
	{
	public:
		FSoundDashboardFilter(ESoundDashboardFilterFlags InFlags, 
			const FString& InName, 
			const FText& InDisplayName, 
			const FName& InIconName,
			const FText& InToolTipText, 
			FLinearColor InColor, 
			TSharedPtr<FFilterCategory> InCategory)
			: FGenericFilter<ESoundDashboardFilterFlags>(InCategory, InName, InDisplayName, FGenericFilter<ESoundDashboardFilterFlags>::FOnItemFiltered())
			, Flags(InFlags)
		{
			ToolTip  = InToolTipText;
			Color    = InColor;
			IconName = InIconName;
		}

		bool IsActive() const {	return bIsActive; }
		ESoundDashboardFilterFlags GetFlags() const { return Flags; }

	private:
		virtual void ActiveStateChanged(bool bActive) override { bIsActive = bActive; }
		virtual bool PassesFilter(ESoundDashboardFilterFlags InItem) const override { return EnumHasAnyFlags(InItem, Flags); }

		ESoundDashboardFilterFlags Flags;
		bool bIsActive = false;
	};

	/**
	* Helper class for pinned items in the dashboard tree
	*	- Contains a weak handle to the original entry (OriginalDataEntry) which is updated from the trace provider
	*	- Copies updated params to PinnedSectionEntry for display
	*/
	class FPinnedSoundEntryWrapper
	{
	public:
		FPinnedSoundEntryWrapper() = delete;
		CRI_API FPinnedSoundEntryWrapper(const TSharedPtr<IDashboardDataTreeViewEntry>& OriginalEntry);

		TSharedPtr<IDashboardDataTreeViewEntry> GetPinnedSectionEntry() const { return PinnedSectionEntry; }
		TSharedPtr<IDashboardDataTreeViewEntry> GetOriginalDataEntry() const { return OriginalDataEntry.IsValid() ? OriginalDataEntry.Pin() : nullptr; }

		CRI_API TSharedPtr<FPinnedSoundEntryWrapper> AddChildEntry(const TSharedPtr<IDashboardDataTreeViewEntry> Child);

		CRI_API void UpdateParams();

		CRI_API void CleanUp();
		CRI_API void MarkToDelete();

		CRI_API bool EntryIsValid() const;

		CRI_API TSharedPtr<IDashboardDataTreeViewEntry> FindOriginalEntryInChildren(const TSharedPtr<IDashboardDataTreeViewEntry>& RootPinnedEntry);

		TArray<TSharedPtr<FPinnedSoundEntryWrapper>> PinnedWrapperChildren;

	private:
		TSharedPtr<IDashboardDataTreeViewEntry> PinnedSectionEntry;
		TWeakPtr<IDashboardDataTreeViewEntry> OriginalDataEntry;
	};

	class FSoundDashboardViewFactory : public FTraceTreeDashboardViewFactory
	{
	public:
		CRI_API FSoundDashboardViewFactory();
		CRI_API virtual ~FSoundDashboardViewFactory();

		CRI_API virtual FName GetName() const override;
		CRI_API virtual FText GetDisplayName() const override;
		CRI_API virtual FSlateIcon GetIcon() const override;
		CRI_API virtual EDefaultDashboardTabStack GetDefaultTabStack() const override;
		CRI_API virtual TSharedRef<SWidget> MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs) override;
		CRI_API virtual void ProcessEntries(FTraceTreeDashboardViewFactory::EProcessReason Reason) override;

		CRI_API TMap<FName, FSoundPlotsWidgetView::FPlotColumnInfo> GetPlotColumnInfo();

		DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnProcessPlotData, const TArray<TSharedPtr<IDashboardDataTreeViewEntry>>& /*DataViewEntries*/, const TArray<TSharedPtr<IDashboardDataTreeViewEntry>>& /*SelectedEntries*/, const bool /*bForceUpdate*/);
		FOnProcessPlotData OnProcessPlotData;

		DECLARE_MULTICAST_DELEGATE_OneParam(FOnUpdatePlotVisibility, const TArray<TSharedPtr<IDashboardDataTreeViewEntry>>& /*DataViewEntries*/);
		FOnUpdatePlotVisibility OnUpdatePlotVisibility;

		DECLARE_MULTICAST_DELEGATE_OneParam(FOnUpdatePlotSelection, const TArray<TSharedPtr<IDashboardDataTreeViewEntry>>& /*SelectedEntries*/);
		FOnUpdatePlotSelection OnUpdatePlotSelection;

	private:
		CRI_API void BindCommands();

		CRI_API virtual TSharedPtr<SWidget> GetFilterBarWidget() override;
		CRI_API virtual TSharedPtr<SWidget> GetFilterBarButtonWidget() override;

		CRI_API bool IsRootItem(const TSharedRef<IDashboardDataTreeViewEntry>& InEntry) const;

		CRI_API TSharedRef<SWidget> GenerateWidgetForRootColumn(const TSharedRef<FTraceTreeDashboardViewFactory::SRowWidget>& InRowWidget, const TSharedRef<IDashboardDataTreeViewEntry>& InRowData, const FName& InColumn, const FText& InValueText);
		CRI_API virtual TSharedRef<SWidget> GenerateWidgetForColumn(const TSharedRef<FTraceTreeDashboardViewFactory::SRowWidget>& InRowWidget, const TSharedRef<IDashboardDataTreeViewEntry>& InRowData, const FName& InColumn) override;
		
		CRI_API virtual TSharedRef<ITableRow> OnGenerateRow(TSharedPtr<IDashboardDataTreeViewEntry> Item, const TSharedRef<STableViewBase>& OwnerTable) override;

		CRI_API virtual TSharedPtr<SWidget> OnConstructContextMenu() override;
		CRI_API virtual void OnSelectionChanged(TSharedPtr<IDashboardDataTreeViewEntry> SelectedItem, ESelectInfo::Type SelectInfo) override;
		CRI_API virtual FReply OnDataRowKeyInput(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) const override;

		CRI_API virtual const TMap<FName, FTraceTreeDashboardViewFactory::FHeaderRowColumnData>& GetHeaderRowColumns() const override;
		CRI_API virtual void OnHiddenColumnsListChanged() override;
		CRI_API virtual const TMap<FName, FTraceTreeDashboardViewFactory::FColumnData>& GetColumns() const override;

		CRI_API virtual void SortTable() override;
		CRI_API virtual bool IsColumnSortable(const FName& ColumnId) const override;
		virtual TArray<TSharedPtr<IDashboardDataTreeViewEntry>>& GetTreeItemsSource() override { return FullTree; }
		CRI_API virtual bool ResetTreeData() override;

		virtual int32 GetDisplayedTreeDepth() const override { return static_cast<int32>(TreeViewingMode); }
		CRI_API virtual bool ShouldAutoExpand(const TSharedPtr<IDashboardDataTreeViewEntry>& Item) const override;

		CRI_API void ChangeTreeViewingMode(const EAtomSoundDashboardTreeViewingOptions SelectedMode, const bool bUpdateEditorSettings = true);
		CRI_API void BuildViewOptionsMenuContent(FMenuBuilder& MenuBuilder);

		CRI_API void ChangeAutoExpandMode(const EAtomSoundDashboardAutoExpandOptions SelectedMode, const bool bUpdateEditorSettings = true);
		CRI_API void RefreshExpansionChecks(const TSharedPtr<IDashboardDataTreeViewEntry>& Entry);
		CRI_API void BuildAutoExpandMenuContent(FMenuBuilder& MenuBuilder);
		CRI_API void BuildVisibleColumnsMenuContent(FMenuBuilder& MenuBuilder);

		CRI_API void FilterText();
		CRI_API void RecursiveSort(TArray<TSharedPtr<IDashboardDataTreeViewEntry>>& OutTree, TFunctionRef<bool(const FSoundDashboardEntry&, const FSoundDashboardEntry&)> Predicate);
		CRI_API void SortByPredicate(TFunctionRef<bool(const FSoundDashboardEntry&, const FSoundDashboardEntry&)> Predicate);

		CRI_API TSharedRef<SWidget> OnGetSettingsMenuContent();
		CRI_API TSharedRef<SWidget> MakeSettingsButtonWidget();

		void UpdateMaxStoppedSoundTimeout();

#if WITH_EDITOR
		void OnReadEditorSettings(const FAtomSoundDashboardSettings& Settings);
		void OnWriteEditorSettings(FAtomSoundDashboardSettings& Settings);

		CRI_API TSharedRef<SWidget> MakeMuteSoloWidget();

		CRI_API TSharedRef<SWidget> CreateMuteSoloButton(const TSharedRef<FTraceTreeDashboardViewFactory::SRowWidget>& InRowWidget,
			const TSharedRef<IDashboardDataTreeViewEntry>& InRowData,
			const FName& InColumn,
			TFunction<void(const TArray<TSharedPtr<IDashboardDataTreeViewEntry>>& /*InEntries*/)> MuteSoloToggleFunc,
			TFunctionRef<bool(const IDashboardDataTreeViewEntry& /*InEntry*/, const bool /*bInCheckChildren*/)> IsMuteSoloFunc);

		CRI_API void ToggleMuteSoloEntries(const TArray<TSharedPtr<IDashboardDataTreeViewEntry>>& InEntries, const EMuteSoloMode InMuteSoloMode);
		CRI_API void MuteSoloFilteredEntries();

		CRI_API TArray<TObjectPtr<UObject>> GetSelectedEditableAssets() const;
#endif // WITH_EDITOR

		void OnTimingViewTimeMarkerChanged(double InTimeMarker);

		CRI_API TSharedRef<SWidget> MakeShowPlotWidget();

		CRI_API TSharedRef<SWidget> CreateShowPlotColumnButton(const TSharedRef<FTraceTreeDashboardViewFactory::SRowWidget>& InRowWidget,
			const TSharedRef<IDashboardDataTreeViewEntry>& InRowData,
			const FName& InColumn,
			TFunction<void(const TArray<TSharedPtr<IDashboardDataTreeViewEntry>>& /*InEntries*/, const bool /*bActivatePlot*/)> ShowPlotToggleFunc,
			TFunctionRef<bool(const IDashboardDataTreeViewEntry& /*InEntry*/)> IsPlotActiveFunc);

		CRI_API void ToggleShowPlotEntries(const TArray<TSharedPtr<IDashboardDataTreeViewEntry>>& InEntries, const bool bShowPlot, const bool bIgnoreCategories = false);
		CRI_API void SetShowPlotRecursive(const TSharedPtr<IDashboardDataTreeViewEntry>& Entry, const bool bShowPlot);
		CRI_API void SetShowPlot(const TSharedPtr<IDashboardDataTreeViewEntry>& Entry, const bool bShowPlot);
		void CleanUpParentPlotEnabledStates(const TSet<uint32>& ActiveSoundsToggledOff);

		void ProcessPlotData();

		CRI_API bool SelectedItemsIncludesAnAsset() const;
		CRI_API bool SelectionIncludesUnpinnedItem() const;
		CRI_API void ClearSelection();

		CRI_API void PinSound();
		CRI_API void UnpinSound();
		
		CRI_API void PinSelectedItems(const TSharedPtr<IDashboardDataTreeViewEntry>& Entry, const TArray<TSharedPtr<IDashboardDataTreeViewEntry>>& SelectedItems);
		CRI_API void UnpinSelectedItems(const TSharedPtr<FPinnedSoundEntryWrapper>& PinnedWrapperEntry, const TArray<TSharedPtr<IDashboardDataTreeViewEntry>>& SelectedItems, const bool bSelectionContainsAssets);

		CRI_API void RecreatePinnedEntries(const TSharedPtr<IDashboardDataTreeViewEntry>& Entry);

		CRI_API void MarkBranchAsPinned(const TSharedPtr<IDashboardDataTreeViewEntry> Entry, const bool bIsPinned);
		CRI_API void InitPinnedItemEntries();
		CRI_API void CreatePinnedEntry(TSharedPtr<IDashboardDataTreeViewEntry> Entry);
		CRI_API void UpdatePinnedSection();
		CRI_API void RebuildPinnedSection();

#if WITH_EDITOR
		CRI_API void BrowseSoundAsset() const;
		CRI_API void OpenSoundAsset() const;
#endif
		// @TODO UE-250399: Hide category pending to implement
		//void HideSound();

		static constexpr ESoundDashboardFilterFlags AllFilterFlags = 
			ESoundDashboardFilterFlags::SoundCue         |
			ESoundDashboardFilterFlags::SoundWave        |
			ESoundDashboardFilterFlags::ExternalSource   |
			ESoundDashboardFilterFlags::ProceduralSource |
			ESoundDashboardFilterFlags::Pinned;

		TSharedPtr<FPinnedSoundEntryWrapper> PinnedItemEntries;
		TArray<TSharedPtr<IDashboardDataTreeViewEntry>> FullTree;

		TSharedPtr<FUICommandList> CommandList;
		TSharedPtr<SWidget> SoundsFilterBar;
		TSharedPtr<SWidget> SoundsFilterBarButton;

		EAtomSoundDashboardTreeViewingOptions TreeViewingMode = EAtomSoundDashboardTreeViewingOptions::FullTree;
		EAtomSoundDashboardAutoExpandOptions AutoExpandMode = EAtomSoundDashboardAutoExpandOptions::Categories;
		ESoundDashboardFilterFlags SelectedFilterFlags = AllFilterFlags;

		float RecentlyStoppedSoundTimeout = 3.0f;

		bool bIsPinnedCategoryFilterEnabled = true;
		bool bShowRecentlyStoppedSounds = false;
		bool bTreeViewModeChanged = false;
		bool bDisplayAmpPeakInDb = true;
		bool bIsMuteFilteredMode = false;
		bool bIsSoloFilteredMode = false;

		TSharedPtr<FVisibleColumnsSettingsMenu<FAtomSoundDashboardVisibleColumns>> VisibleColumnsSettingsMenu;
		TOptional<FAtomSoundDashboardVisibleColumns> InitVisibleColumnSettings;
		FAtomSoundPlotsDashboardPlotRanges DefaultPlotRanges;
	};
} // namespace

#undef CRI_API
