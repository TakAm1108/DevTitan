
#pragma once

#include "Templates/SharedPointer.h"

#include "Views/TableDashboardViewFactory.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace Atom::Insights
{
	class FAudioBusTraceProvider;
	struct FAudioBusDashboardEntry;

	class FAudioBusDashboardViewFactory : public FTraceObjectTableDashboardViewFactory
	{
	public:
		CRI_API FAudioBusDashboardViewFactory();
		CRI_API virtual ~FAudioBusDashboardViewFactory();

		CRI_API virtual FName GetName() const override;
		CRI_API virtual FText GetDisplayName() const override;
		CRI_API virtual FSlateIcon GetIcon() const override;
		CRI_API virtual EDefaultDashboardTabStack GetDefaultTabStack() const override;
		CRI_API virtual TSharedRef<SWidget> MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs) override;

	protected:
		enum class CRI_API EAudioBusTypeComboboxSelection : uint8
		{
			AssetBased,
			CodeGenerated,
			All
		};

		CRI_API TSharedRef<SWidget> MakeAudioBusTypeFilterWidget();

		CRI_API virtual TSharedRef<SWidget> GenerateWidgetForColumn(TSharedRef<IDashboardDataViewEntry> InRowData, const FName& InColumnName) override;
		CRI_API virtual void ProcessEntries(FTraceTableDashboardViewFactory::EProcessReason Reason) override;
		CRI_API virtual const TMap<FName, FTraceTableDashboardViewFactory::FColumnData>& GetColumns() const override;

		CRI_API void RebuildAudioMeters() const;
		CRI_API bool ShouldUpdateAudioMeter(const FAudioBusDashboardEntry& InAudioBusDashboardEntry) const;
		CRI_API void UpdateAudioMeters() const;
		CRI_API void ReactivateAudioMeters();

		CRI_API virtual void SortTable() override;

		CRI_API void FilterByAudioBusName();
		CRI_API void FilterByAudioBusType();

		CRI_API void HandleOnAudioBusAdded(const uint32 InAudioBusID);
		CRI_API void HandleOnAudioBusRemoved(const uint32 InAudioBusID);
		CRI_API void HandleOnAudioBusStarted(const uint32 InAudioBusID);

		CRI_API void HandleOnTimeMarkerUpdated();
		CRI_API void HandleOnTimeControlMethodReset();

		CRI_API void RequestListRefresh();

		TSharedPtr<FAudioBusTraceProvider> AudioBusProvider;

		TSet<uint32> CheckedAudioBuses;
		TSet<uint32> PendingToReactivateAudioBusIDs;

		bool bShouldRebuildAudioMeters = false;
		bool bListRefreshed = false;
		bool bShouldReactivateAudioMeters = false;

		using FComboboxSelectionItem = TPair<EAudioBusTypeComboboxSelection, FText>;
		TArray<TSharedPtr<FComboboxSelectionItem>> AudioBusTypes;
		TSharedPtr<FComboboxSelectionItem> SelectedAudioBusType;
	};
} // namespace

#undef CRI_API
