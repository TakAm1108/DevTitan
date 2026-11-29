
#pragma once

#include "Filters/GenericFilter.h"
#include "Templates/SharedPointer.h"

#include "Settings/AtomEventLogSettings.h"
#include "Settings/AtomVisibleColumnsSettingsMenu.h"
#include "Views/TableDashboardViewFactory.h"
#include "Views/SAudioFilterBar.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace Atom::Insights
{
	class FAtomEventLogTraceProvider;

	using FEventLogFilterID = int32;

	class FAtomEventLogFilter : public FGenericFilter<FEventLogFilterID>
	{
	public:
		FAtomEventLogFilter
		(
			const FEventLogFilterID InFilterID,
			const FString& InName,
			const FText& InDisplayName,
			const FName& InIconName,
			const FText& InToolTipText,
			FLinearColor InColor,
			TSharedPtr<FFilterCategory> InCategory
		)
		: FGenericFilter<FEventLogFilterID>(InCategory, InName, InDisplayName, FGenericFilter<FEventLogFilterID>::FOnItemFiltered())
		, FilterID(InFilterID)
		{
			ToolTip = InToolTipText;
			Color = InColor;
			IconName = InIconName;
		}

		bool IsActive() const { return bIsActive; }
		FEventLogFilterID GetFilterID() const { return FilterID; }

	private:
		virtual void ActiveStateChanged(bool bActive) override { bIsActive = bActive; }
		virtual bool PassesFilter(FEventLogFilterID InItem) const override { return FilterID == InItem; }

		const FEventLogFilterID FilterID;
		bool bIsActive = false;
	};

	class FAtomEventLogDashboardViewFactory : public FTraceObjectTableDashboardViewFactory
	{
	public:
		CRI_API FAtomEventLogDashboardViewFactory();
		CRI_API virtual ~FAtomEventLogDashboardViewFactory();

		CRI_API static const TMap<FString, TSet<FString>> GetInitEventTypeFilters();

		CRI_API virtual FName GetName() const override;
		CRI_API virtual FText GetDisplayName() const override;
		CRI_API virtual EDefaultDashboardTabStack GetDefaultTabStack() const override;
		CRI_API virtual FSlateIcon GetIcon() const override;
		
		CRI_API virtual FReply OnDataRowKeyInput(const FGeometry& Geometry, const FKeyEvent& KeyEvent) const override;
		CRI_API virtual TSharedRef<SWidget> MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs) override;
		CRI_API virtual void RefreshFilteredEntriesListView() override;

	protected:
		CRI_API virtual void ProcessEntries(FTraceTableDashboardViewFactory::EProcessReason Reason) override;
		CRI_API virtual const TMap<FName, FTraceTableDashboardViewFactory::FColumnData>& GetColumns() const override;

		CRI_API virtual void SortTable() override;
		CRI_API virtual bool IsColumnSortable(const FName& ColumnID) const override;
		CRI_API void OnHiddenColumnsListChanged() override;

		CRI_API virtual TSharedPtr<SWidget> CreateFilterBarButtonWidget() override;
		CRI_API virtual TSharedRef<SWidget> CreateFilterBarWidget() override;

		CRI_API virtual TSharedRef<SWidget> CreateSettingsButtonWidget() override;
		CRI_API virtual TSharedRef<SWidget> OnGetSettingsMenuContent() override;
		CRI_API virtual FText OnGetSettingsMenuToolTip() override;

		CRI_API virtual TSharedPtr<SWidget> OnConstructContextMenu() override;

		CRI_API virtual void OnSelectionChanged(TSharedPtr<IDashboardDataViewEntry> SelectedItem, ESelectInfo::Type SelectInfo) override;
		virtual bool ClearSelectionOnClick() const override { return true; }
		virtual bool EnableHorizontalScrollBox() const override { return false; }
		CRI_API virtual void OnListViewScrolled(double InScrollOffset) override;
		CRI_API virtual void OnFinishedScrolling();
		CRI_API virtual const FTableRowStyle* GetRowStyle() const override;

#if WITH_EDITOR
		virtual TSharedRef<SWidget> MakeAssetMenuBar() const override { return SNullWidget::NullWidget; }
#endif // WITH_EDITOR

	private:
		void OnAnalysisStarting(const double Timestamp);

		void UpdateCustomEventLogFilters(const IDashboardDataViewEntry& Entry);
		TSharedRef<FAtomEventLogFilter> CreateNewEventFilterType(const TSharedPtr<FFilterCategory>& FilterCategory, const FString& EventType);
		bool PassesEventTypeFilter(const FEventLogFilterID EventLogID) const;

		void BuildVisibleColumnsMenuContent(FMenuBuilder& MenuBuilder);
		void BuildAutoStopCachingMenuContent(FMenuBuilder& MenuBuilder);

		void SortByPredicate(TFunctionRef<bool(const class FAtomEventLogDashboardEntry&, const class FAtomEventLogDashboardEntry&)> Predicate);

#if WITH_EDITOR
		void OnReadEditorSettings(const FAtomEventLogSettings& InSettings);
		void OnWriteEditorSettings(FAtomEventLogSettings& OutSettings);

		void OnCacheChunkOverwritten(const double NewCacheStartTimestamp);

		void RemoveDeletedCustomEvents(const TMap<FString, FAtomEventLogCustomEvents>& CustomEventsFromSettings);
		void AddNewCustomEvents(const TMap<FString, FAtomEventLogCustomEvents>& CustomEventsFromSettings);

		void RefreshFilterBarFromSettings(const TSet<FString>& EventFilters);
#endif // WITH_EDITOR

		void OnTimingViewTimeMarkerChanged(double InTimeMarker);

		void UpdateCacheMessageProcessMethod();

		void BindCommands();
		void ResetInspectTimestamp();

		void ClearActiveAtomRuntimeEntries();

		void OnUpdateAutoScroll();

		double GetTimestampRelativeToAnalysisStart(const double Timestamp) const;

		TSharedPtr<FAtomEventLogTraceProvider> AtomEventLogTraceProvider;

		TSharedPtr<SWidget> DashboardWidget;
		TSharedPtr<SAudioFilterBar<FEventLogFilterID>> FilterBar;

		TSharedPtr<SWidget> SettingsAreaWidget;

		TMap<FString, TSharedPtr<FFilterCategory>> FilterCategories;
		TMap<FString, FEventLogFilterID> EventFilterTypes;

		TSharedPtr<FUICommandList> CommandList;
		TSharedPtr<FVisibleColumnsSettingsMenu<FAtomEventLogVisibleColumns>> VisibleColumnsSettingsMenu;

		TWeakPtr<IDashboardDataViewEntry> FocusedItem;
		
		const TMap<FString, TSet<FString>> InitEventTypeFilters;
		TMap<FString, FAtomEventLogCustomEvents> CachedCustomEventSettings;

		double BeginTimestamp = 0.0;
		bool bAutoScroll = true;

#if WITH_EDITOR
		enum class EAutoStopCachingMode
		{
			WhenInLastChunk,
			OnInspect,
			Never
		};

		EAutoStopCachingMode AutoStopCachingMode = EAutoStopCachingMode::WhenInLastChunk;
#endif // WITH_EDITOR
	};
} // namespace

#undef CRI_API
