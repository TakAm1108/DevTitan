
#pragma once

#include "Templates/SharedPointer.h"
#include "Views/TableDashboardViewFactory.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace Atom::Insights
{
	class FSubmixTraceProvider;
	struct FSubmixDashboardEntry;

	class FSubmixDashboardViewFactory : public FTraceObjectTableDashboardViewFactory
	{
	public:
		CRI_API FSubmixDashboardViewFactory();
		CRI_API virtual ~FSubmixDashboardViewFactory();

		CRI_API virtual FName GetName() const override;
		CRI_API virtual FText GetDisplayName() const override;
		CRI_API virtual FSlateIcon GetIcon() const override;
		CRI_API virtual EDefaultDashboardTabStack GetDefaultTabStack() const override;
		CRI_API virtual TSharedRef<SWidget> MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs) override;

		CRI_API static void SendSubmixEnvelopeFollowerCVar(const bool bEnableEnvelopeFollower, const FSubmixDashboardEntry& SubmixDashboardEntry);
		CRI_API static void SendSubmixLevelMeterCVar(const bool bEnableLevelMeter, const FSubmixDashboardEntry& SubmixDashboardEntry);

		DECLARE_MULTICAST_DELEGATE_OneParam(FOnSubmixSelectionChanged, const TWeakObjectPtr<UObject> /*AtomRack or AtomBus*/);
		CRI_API static FOnSubmixSelectionChanged OnSubmixSelectionChanged;

	protected:
		CRI_API virtual TSharedRef<SWidget> GenerateWidgetForColumn(TSharedRef<IDashboardDataViewEntry> InRowData, const FName& InColumnName) override;
		CRI_API virtual void ProcessEntries(FTraceTableDashboardViewFactory::EProcessReason Reason) override;
		CRI_API virtual const TMap<FName, FTraceTableDashboardViewFactory::FColumnData>& GetColumns() const override;
		CRI_API virtual void OnSelectionChanged(TSharedPtr<IDashboardDataViewEntry> SelectedItem, ESelectInfo::Type SelectInfo) override;
		
		CRI_API void RebuildAudioMeters() const;
		CRI_API bool ShouldUpdateAudioMeter(const FSubmixDashboardEntry& InSubmixDashboardEntry) const;
		CRI_API void UpdateAudioMeters() const;
		CRI_API void ReactivateAudioMeters();

		CRI_API virtual void SortTable() override;

		CRI_API void HandleOnSubmixAdded(const uint32 InSubmixID);
		CRI_API void HandleOnSubmixRemoved(const uint32 InSubmixID);
		CRI_API void HandleOnSubmixLoaded(const uint32 InSubmixID);
		CRI_API void HandleOnTimeMarkerUpdated();
		CRI_API void HandleOnTimeControlMethodReset();

		void RequestListRefresh();

		TSharedPtr<FSubmixTraceProvider> SubmixProvider;

		TSet<uint32> CheckedSubmixes;
		TSet<uint32> PendingToReactivateSubmixIds;

		bool bShouldRebuildAudioMeters = false;
		bool bListRefreshed = false;
		bool bShouldReactivateAudioMeters = false;
	};
} // namespace

#undef CRI_API
