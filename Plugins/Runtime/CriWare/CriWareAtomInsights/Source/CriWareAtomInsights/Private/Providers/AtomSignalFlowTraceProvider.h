
#pragma once

#include "AtomInsightsTraceProviderBase.h"
#include "Messages/AtomSignalFlowTraceMessages.h"

namespace Atom::Insights
{
	class FAtomSignalFlowTraceProvider : public TRuntimeDataMapTraceProvider<FSignalFlowEntryKey, TSharedPtr<FSignalFlowDashboardEntry>>, public TSharedFromThis<FAtomSignalFlowTraceProvider>
	{
	public:
		FAtomSignalFlowTraceProvider();
		virtual ~FAtomSignalFlowTraceProvider() = default;

		static FName GetName_Static();

		virtual UE::Trace::IAnalyzer* ConstructAnalyzer(TraceServices::IAnalysisSession& InSession) override;
		virtual void Reset() override;
		virtual void OnTimingViewTimeMarkerChanged(double TimeMarker) override;

		DECLARE_MULTICAST_DELEGATE(FOnRequestGraphRefresh);
		FOnRequestGraphRefresh OnRequestGraphRefresh;

		DECLARE_MULTICAST_DELEGATE(FOnResetGraph);
		FOnResetGraph OnResetGraph;

	private:
		virtual bool ProcessMessages() override;

		// OutActiveEntriesTracker collects every entry touched while rebuilding the graph at a given time
		// marker, so entries that are no longer referenced at that time can be pruned. Left null on the
		// live path, where entries are removed by their own stop messages instead.
		TSharedPtr<FSignalFlowDashboardEntry>* CreateEntry(const IAtomCachedMessage& Msg, const FAtomRuntimeId RuntimeID, const ESignalFlowEntryType EntryType, const uint32 NodeID, TSet<FSignalFlowEntryKey>* OutActiveEntriesTracker = nullptr);
		TSharedPtr<FSignalFlowDashboardEntry>* CreateAtomRuntimeEntry(const IAtomCachedMessage& Msg, const FAtomRuntimeId RuntimeID, TSet<FSignalFlowEntryKey>* OutActiveEntriesTracker = nullptr);
		TSharedPtr<FSignalFlowDashboardEntry>* CreateOwnerEntry(const FSoundStartMessage& Msg, TSet<FSignalFlowEntryKey>* OutActiveEntriesTracker = nullptr);
		TSharedPtr<FSignalFlowDashboardEntry>* CreateSoundSourceEntry(const FSoundPlaybackStartMessage& Msg, TSet<FSignalFlowEntryKey>* OutActiveEntriesTracker = nullptr);
		TSharedPtr<FSignalFlowDashboardEntry>* CreateAudioBusEntry(const FAudioBusStartMessage& Msg, TSet<FSignalFlowEntryKey>* OutActiveEntriesTracker = nullptr);
		TSharedPtr<FSignalFlowDashboardEntry>* CreateBusEntry(const FSubmixMessageBase& Msg, TSet<FSignalFlowEntryKey>* OutActiveEntriesTracker = nullptr);

		void ProcessNewAudioBusEntry(const FAudioBusStartMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry);
		void ProcessNewBusEntry(const FSubmixLoadedMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry);
		void ProcessNewBusEntry(const FSubmixAlivePingMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry);
		void ProcessNewBusEntry(const FSubmixMessageBase& Msg, const FString& InName, const bool bInIsMainSubmix, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry);
		void ProcessNewSoundSourceEntry(const FSoundPlaybackStartMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry, TSet<FSignalFlowEntryKey>* OutActiveEntriesTracker = nullptr);
		void ProcessStopMessage(const FAtomRuntimeId RuntimeID, const double MsgTimestamp, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry, TSet<FSignalFlowEntryKey>& OutRemovedKeys);

		void ProcessOutputSendMessage(TSharedPtr<FSignalFlowDashboardEntry>* OutEntry, const FSignalFlowEntryKey& OutputEntryKey, const float SendLevel);
		void RemoveOutputSendMessage(TSharedPtr<FSignalFlowDashboardEntry>* OutEntry, const FSignalFlowEntryKey& OutputEntryKey);
		void ProcessSoundToBusSendMessage(const FSoundToBusSendMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry);
		void ProcessSubmixToSubmixSendMessage(const FSubmixToSubmixSendMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry);

		void CollectSendInfoForTimestamp(const FSignalFlowEntryKey& EntryKey, TSharedPtr<FSignalFlowDashboardEntry>* Entry, const FAtomInsightsCacheManager& CacheManager, const double TimeMarker, const double RangeCheckStart);
		void CollectParamsForTimestamp(const FAtomInsightsCacheManager& CacheManager, const TSet<FSignalFlowEntryKey>& ActiveEntries, const double TimeMarker);

		void LinkInput(const FSignalFlowDashboardEntry& Entry, const FSignalFlowEntryKey& OutputKey, const FAtomRuntimeId RuntimeID);
		void TidyConnections(const TSet<FSignalFlowEntryKey>& RemovedKeys);

		FSignalFlowMessages TraceMessages;

		bool bForceGraphRefresh = false;
	};
} // namespace
