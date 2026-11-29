
#pragma once

#include "AtomInsightsTraceProviderBase.h"
#include "Messages/SoundSpatializationTraceMessages.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace Atom::Insights
{
	class CRI_API FSoundSpatializationTraceProvider
		: public TRuntimeDataMapTraceProvider<uint32, TSharedPtr<FSoundSpatializationDashboardEntry>>
		, public TSharedFromThis<FSoundSpatializationTraceProvider>
	{
	public:
		FSoundSpatializationTraceProvider()
			: TRuntimeDataMapTraceProvider<uint32, TSharedPtr<FSoundSpatializationDashboardEntry>>(GetName_Static())
		{
		}

		virtual ~FSoundSpatializationTraceProvider() = default;

		static FName GetName_Static();

		virtual UE::Trace::IAnalyzer* ConstructAnalyzer(TraceServices::IAnalysisSession& InSession) override;

		/** Latest known transform for a given listener of a given runtime, as seen in the trace. */
		bool FindListenerTransform(FAtomRuntimeId RuntimeID, int32 ListenerIndex, FTransform& OutTransform) const;

	private:
		virtual bool ProcessMessages() override;
		virtual void OnTimingViewTimeMarkerChanged(double TimeMarker) override;

		void RemoveEntriesForStoppedSound(FAtomRuntimeId RuntimeID, uint32 ActiveSoundPlayOrder);
		void SetVirtualizedForActiveSound(FAtomRuntimeId RuntimeID, uint32 ActiveSoundPlayOrder, bool bVirtualized);
		void SetNameForActiveSound(FAtomRuntimeId RuntimeID, uint32 ActiveSoundPlayOrder, FName InName);

		FSoundSpatializationMessages TraceMessages;

		// RuntimeID -> (ListenerIndex -> latest transform)
		TMap<FAtomRuntimeId, TMap<int32, FTransform>> ListenerTransforms;
	};
} // namespace

#undef CRI_API
