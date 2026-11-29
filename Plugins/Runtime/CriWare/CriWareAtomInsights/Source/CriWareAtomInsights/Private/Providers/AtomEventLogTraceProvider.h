
#pragma once

#include "AtomInsightsTraceProviderBase.h"
#include "Messages/AtomEventLogTraceMessages.h"

namespace Atom::Insights
{
	class FAtomEventLogTraceProvider
		: public TRuntimeDataMapTraceProvider<uint32, TSharedPtr<FAtomEventLogDashboardEntry>>
		, public TSharedFromThis<FAtomEventLogTraceProvider>
	{
	public:
		FAtomEventLogTraceProvider();
		virtual ~FAtomEventLogTraceProvider();

		virtual UE::Trace::IAnalyzer* ConstructAnalyzer(TraceServices::IAnalysisSession& InSession) override;

		static FName GetName_Static();

		virtual void ClearActiveAtomRuntimeEntries() override;

	protected:
		virtual bool IsMessageProcessingPaused() const override;
		virtual void OnTraceChannelsEnabled() override { /* Do Nothing */ }

	private:
		virtual bool ProcessMessages() override;
		virtual bool ProcessManuallyUpdatedEntries() override;

		TSharedPtr<FAtomEventLogDashboardEntry> CreateNewEntry(const FAtomEventLogMessage& Msg);

		void OnCacheChunkOverwritten(const double NewCacheStartTimestamp);
		double GetAboutToBeDeletedFromCacheTimeThreshold() const;

		FAtomEventLogMessages TraceMessages;

		struct FActorInformation
		{
			const FString ActorLabel;
			const FName ActorIconName;
			const FAtomRuntimeId AtomRuntimeID = 0;
		};

		TMap<uint32, FActorInformation> PlayOrderToActorInfoMap;

		double CacheStartTimestamp = 0.0;
		bool bCacheChunksUpdated = false;
	};
} // namespace UE::Audio::Insights
