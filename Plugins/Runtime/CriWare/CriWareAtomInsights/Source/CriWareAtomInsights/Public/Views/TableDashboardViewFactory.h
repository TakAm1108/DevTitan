
#pragma once

#include "Delegates/DelegateCombinations.h"
#include "Templates/SharedPointer.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Views/SHeaderRow.h"
#include "Widgets/Views/SListView.h"

#include "AtomInsightsTypes.h"

#include "AtomInsightsDataSource.h"
#include "Views/DashboardViewFactory.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace Atom::Insights
{
	template <typename ItemType>
	class SScrollableListView : public SListView<ItemType>
	{
	public:
		void Construct(const typename SListView<ItemType>::FArguments& InArgs)
		{
			SListView<ItemType>::Construct(InArgs);
		}

		virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
		{
			OnMouseWheelDetected.Broadcast();

			return SListView<ItemType>::OnMouseWheel(MyGeometry, MouseEvent);
		}

		DECLARE_MULTICAST_DELEGATE(FOnMouseWheel);
		FOnMouseWheel OnMouseWheelDetected;
	};

	class  IObjectDashboardEntry : public IDashboardDataViewEntry
	{
	public:
		virtual ~IObjectDashboardEntry() = default;

		virtual FText GetDisplayName() const = 0;
		virtual const UObject* GetObject() const = 0;
		virtual UObject* GetObject() = 0;
	};

	struct FSoundAssetDashboardEntry : public IObjectDashboardEntry
	{
		virtual ~FSoundAssetDashboardEntry() = default;

		CRI_API virtual FText GetDisplayName() const override;
		CRI_API virtual const UObject* GetObject() const override;
		CRI_API virtual UObject* GetObject() override;
		CRI_API virtual bool IsValid() const override;

		FAtomRuntimeId RuntimeID = INDEX_NONE;
		uint32 PlayOrder = INDEX_NONE;
		uint64 ComponentID = TNumericLimits<uint64>::Max();
		double Timestamp = 0.0;
		FString Name;
		FLinearColor Color = FLinearColor::MakeRandomColor();
	};

	class FTraceTableDashboardViewFactory : public FTraceDashboardViewFactoryBase, public TSharedFromThis<FTraceTableDashboardViewFactory>
	{
	public:
		CRI_API FTraceTableDashboardViewFactory();
		CRI_API virtual ~FTraceTableDashboardViewFactory();

	protected:
		struct SRowWidget : public SMultiColumnTableRow<TSharedPtr<IDashboardDataViewEntry>>
		{
			SLATE_BEGIN_ARGS(SRowWidget)
				: _Style(nullptr)
				{}
				SLATE_STYLE_ARGUMENT(FTableRowStyle, Style)
			SLATE_END_ARGS()

			void Construct(const FArguments& InArgs, const TSharedRef<STableViewBase>& InOwnerTable, TSharedPtr<IDashboardDataViewEntry> InData, TSharedRef<FTraceTableDashboardViewFactory> InFactory);
			virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& Column) override;

			TSharedPtr<IDashboardDataViewEntry> Data;
			TSharedPtr<FTraceTableDashboardViewFactory> Factory;
		};

	public:
		CRI_API virtual TSharedRef<SWidget> GenerateWidgetForColumn(TSharedRef<IDashboardDataViewEntry> InRowData, const FName& Column);
		CRI_API virtual FReply OnDataRowKeyInput(const FGeometry& Geometry, const FKeyEvent& KeyEvent) const;
		CRI_API virtual TSharedRef<SWidget> MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs) override;
		CRI_API virtual void RefreshFilteredEntriesListView();

		enum class EProcessReason : uint8
		{
			None,
			FilterUpdated,
			EntriesUpdated
		};

	protected:
		CRI_API void Tick(float InElapsed);

		template<typename TableProviderType>
		bool FilterEntries(TFunctionRef<bool(const IDashboardDataViewEntry&)> IsFiltered)
		{
			const TSharedPtr<const TableProviderType> Provider = FindProvider<const TableProviderType>();
			if (Provider.IsValid())
			{
				if (const typename TableProviderType::FRuntimeData* RuntimeData = Provider->FindFilteredRuntimeData())
				{
					DataViewEntries.Reset();

					auto TransformEntry = [](const typename TableProviderType::FEntryPair& Pair)
					{
						return StaticCastSharedPtr<IDashboardDataViewEntry>(Pair.Value);
					};

					if (SearchBoxFilterText.IsEmpty())
					{
						Algo::Transform(*RuntimeData, DataViewEntries, TransformEntry);
					}
					else
					{
						auto FilterEntry = [this, &IsFiltered](const typename TableProviderType::FEntryPair& Pair)
						{
							return !IsFiltered((const IDashboardDataViewEntry&)(*Pair.Value));
						};
						Algo::TransformIf(*RuntimeData, DataViewEntries, FilterEntry, TransformEntry);
					}
					
					// Sort list
					RequestSort();

					return true;
				}
				else
				{
					if (!DataViewEntries.IsEmpty())
					{
						DataViewEntries.Empty();
						return true;
					}
				}
			}

			return false;
		}

		template <typename TDataViewEntry>
		void SortByPredicate(TFunctionRef<bool(const TDataViewEntry&, const TDataViewEntry&)> Predicate)
		{
			auto SortDashboardEntries = [this](const TSharedPtr<IDashboardDataViewEntry>& First, const TSharedPtr<IDashboardDataViewEntry>& Second, TFunctionRef<bool(const TDataViewEntry&, const TDataViewEntry&)> Predicate_Internal)
				{
					return Predicate_Internal(CastEntry<TDataViewEntry>(*First), CastEntry<TDataViewEntry>(*Second));
				};

			if (SortMode == EColumnSortMode::Ascending)
			{
				DataViewEntries.Sort([&SortDashboardEntries, &Predicate](const TSharedPtr<IDashboardDataViewEntry>& A, const TSharedPtr<IDashboardDataViewEntry>& B)
				{
					return SortDashboardEntries(A, B, Predicate);
				});
			}
			else if (SortMode == EColumnSortMode::Descending)
			{
				DataViewEntries.Sort([&SortDashboardEntries, &Predicate](const TSharedPtr<IDashboardDataViewEntry>& A, const TSharedPtr<IDashboardDataViewEntry>& B)
				{
					return SortDashboardEntries(B, A, Predicate);
				});
			}
		}

#if WITH_EDITOR
		virtual bool IsDebugDrawEnabled() const { return false; }
		virtual void DebugDraw(float InElapsed, const TArray<TSharedPtr<IDashboardDataViewEntry>>& InSelectedItems, FAtomRuntimeId RuntimeID) const { }
#endif // WITH_EDITOR

		struct FColumnData
		{
			const FText DisplayName;
			const TFunction<FText(const IDashboardDataViewEntry&)> GetDisplayValue;
			const TFunction<FName(const IDashboardDataViewEntry&)> GetIconName;
			bool bDefaultHidden = false;
			const float FillWidth = 1.0f;
			const EHorizontalAlignment Alignment = HAlign_Left;
			const TFunction<FLinearColor(const IDashboardDataViewEntry&)> GetIconColor = nullptr;
			const TFunction<FText(const IDashboardDataViewEntry&)> GetIconTooltip = nullptr;
			const TFunction<FSlateColor(const IDashboardDataViewEntry&)> GetDisplayColor;
		};

		virtual const TMap<FName, FColumnData>& GetColumns() const = 0;
		virtual void ProcessEntries(EProcessReason Reason) = 0;

		CRI_API const FText& GetSearchFilterText() const;

		virtual void SortTable() = 0;
		virtual bool IsColumnSortable(const FName& ColumnId) const { return true; }

		virtual void OnHiddenColumnsListChanged() {}

		virtual TSharedPtr<SWidget> CreateFilterBarButtonWidget() { return nullptr; }
		virtual TSharedRef<SWidget> CreateFilterBarWidget() { return SNullWidget::NullWidget; }

		CRI_API virtual TSharedRef<SWidget> CreateSettingsButtonWidget();
		virtual TSharedRef<SWidget> OnGetSettingsMenuContent() { return SNullWidget::NullWidget; }
		virtual FText OnGetSettingsMenuToolTip() { return FText::GetEmpty(); }

		CRI_API virtual TSharedPtr<SWidget> OnConstructContextMenu();
		CRI_API virtual void OnSelectionChanged(TSharedPtr<IDashboardDataViewEntry> SelectedItem, ESelectInfo::Type SelectInfo);
		virtual bool ClearSelectionOnClick() const { return false; }

		virtual bool EnableHorizontalScrollBox() const { return true; }
		virtual void OnListViewScrolled(double InScrollOffset) {}
		virtual void OnFinishedScrolling() {}

		virtual const FTableRowStyle* GetRowStyle() const { return nullptr; }
		CRI_API virtual FSlateColor GetRowColor(const TSharedPtr<IDashboardDataViewEntry>& InRowDataPtr);

		EProcessReason UpdateFilterReason = EProcessReason::None;
		FTSTicker::FDelegateHandle TickerHandle;

		FDelegateHandle OnEntriesUpdatedHandle;

		TArray<TSharedPtr<IDashboardDataViewEntry>> DataViewEntries;
		TMap<FName, uint64> UpdateIds;

		TSharedPtr<SWidget> DashboardWidget;
		TSharedPtr<SHeaderRow> HeaderRowWidget;
		TSharedPtr<SScrollableListView<TSharedPtr<IDashboardDataViewEntry>>> FilteredEntriesListView;
		TSharedPtr<SWidget> FilterBarButton;

		FName SortByColumn;
		EColumnSortMode::Type SortMode = EColumnSortMode::None;

	private:
		CRI_API TSharedRef<SHeaderRow> MakeHeaderRowWidget();
		CRI_API void SetSearchBoxFilterText(const FText& NewText);

		CRI_API EColumnSortMode::Type GetColumnSortMode(const FName InColumnId) const;
		CRI_API void RequestSort();
		CRI_API void OnColumnSortModeChanged(const EColumnSortPriority::Type InSortPriority, const FName& InColumnId, const EColumnSortMode::Type InSortMode);

		TSharedRef<SWidget> CreateHorizontalScrollBox();

		TSharedPtr<SSearchBox> SearchBoxWidget;
		FText SearchBoxFilterText;
	};

	class FTraceObjectTableDashboardViewFactory : public FTraceTableDashboardViewFactory
	{
	public:
		virtual ~FTraceObjectTableDashboardViewFactory() = default;

		CRI_API virtual TSharedRef<SWidget> GenerateWidgetForColumn(TSharedRef<IDashboardDataViewEntry> InRowData, const FName& Column) override;
		CRI_API virtual FReply OnDataRowKeyInput(const FGeometry& Geometry, const FKeyEvent& KeyEvent) const override;
		CRI_API virtual TSharedRef<SWidget> MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs) override;
		CRI_API virtual void OnSelectionChanged(TSharedPtr<IDashboardDataViewEntry> SelectedItem, ESelectInfo::Type SelectInfo) override;

	protected:
#if WITH_EDITOR
		CRI_API virtual TSharedRef<SWidget> MakeAssetMenuBar() const;

		CRI_API TArray<UObject*> GetSelectedEditableAssets() const;

		CRI_API bool OpenAsset() const;
		CRI_API bool BrowseToAsset() const;
#endif // WITH_EDITOR
	};
} // namespace

#undef CRI_API
