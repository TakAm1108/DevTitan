
#pragma once

#include "AtomInsightsTraceProviderBase.h"
#include "Messages/SoundTraceMessages.h"
#include "UObject/NameTypes.h"

/**
 *	Trace provider for the "Sounds Dashboard"
 *	
 *	"Sounds Dashboard" displays active audio in the following tree structure:
 *	- Category											(i.e. The EntryType of the sound asset, e.g. SoundCue, MetaSound etc)
 *		- Active Sound									(i.e. The Active Sound instance playing)
 *			- Sound Playback Instances (optional)		(i.e. If an entry type can have multiple sound playbacks playing simultaneously (e.g. SoundCue)
 *														, individual sound playbacks are shown here)
 */
namespace Atom::Insights
{
	class FSoundTraceProvider
		: public TRuntimeDataMapTraceProvider<ESoundDashboardEntryType, TSharedPtr<FSoundDashboardEntry>>
		, public TSharedFromThis<FSoundTraceProvider>
	{
	public:
		FSoundTraceProvider();
		virtual ~FSoundTraceProvider();

		static FName GetName_Static();

		virtual UE::Trace::IAnalyzer* ConstructAnalyzer(TraceServices::IAnalysisSession& InSession) override;

		virtual bool ProcessMessages() override;
		virtual bool ProcessManuallyUpdatedEntries() override;

		void SetDashboardTimeoutTime(const double InTimeOutTime) { DashboardTimeoutTime = InTimeOutTime; }

		DECLARE_MULTICAST_DELEGATE(FOnProcessPlotData);
		FOnProcessPlotData OnProcessPlotData;

	private:
		void GetOrCreateActiveSoundEntry(const FSoundStartMessage& Msg, TSharedPtr<FSoundDashboardEntry>& OutReturnedSoundEntry);
		void CreateAndGetActiveSoundEntryIfNotFound(const FSoundStartMessage& Msg, TSharedPtr<FSoundDashboardEntry>& OutReturnedSoundEntry);
		void GetActiveSoundEntryFromIDs(const uint32 PlayOrderID, TSharedPtr<FSoundDashboardEntry>& OutSoundEntry);
		void RemoveActiveSoundEntry(TSharedPtr<FSoundDashboardEntry> OutEntry);

		void UpdateAggregateActiveSoundData();
		void CollectAggregateData(FSoundDashboardEntry& ActiveSoundEntry);

		virtual void OnTimingViewTimeMarkerChanged(double TimeMarker) override;
		virtual void OnTimeControlMethodReset() override;

		void CollectParamsForTimestamp(const FAtomInsightsCacheManager& CacheManager, const double TimeMarker);

		void CacheIsPlottingFlagRecursive(const TSharedPtr<IDashboardDataTreeViewEntry>& Entry);
		void ResetDataBuffersRecursive(const TSharedPtr<IDashboardDataTreeViewEntry>& Entry);

		FSoundMessages TraceMessages;

		struct SoundEntryKeys
		{
			const ESoundDashboardEntryType EntryType;
			const FAtomRuntimeId RuntimeID;
		};

		struct SoundMessageIDs
		{
			const FAtomRuntimeId RuntimeID;
			const uint32 ActiveSoundPlayOrder;
		};

		TMap<uint32, SoundEntryKeys> ActiveSoundToEntryKeysMap;
		TArray<SoundMessageIDs> EntriesTimingOut;
		TSet<uint32> SoundsStoppedBeforeStart;
		TSet<uint64> PlottingSoundEntries;

		double DashboardTimeoutTime = 3.0;
		 
#if WITH_EDITOR
		FDelegateHandle OnReadSettingsHandle;
#endif // WITH_EDITOR
	};
} // namespace UE::Audio::Insights
