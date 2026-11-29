
#pragma once

#include "AtomInsightsTraceProviderBase.h"
#include "Messages/VirtualLoopTraceMessages.h"

namespace Atom::Insights
{
	class FVirtualLoopTraceProvider
		: public TRuntimeDataMapTraceProvider<uint32, TSharedPtr<FVirtualLoopDashboardEntry>>
		, public TSharedFromThis<FVirtualLoopTraceProvider>
	{
	public:
		FVirtualLoopTraceProvider()
			: TRuntimeDataMapTraceProvider<uint32, TSharedPtr<FVirtualLoopDashboardEntry>>(GetName_Static())
		{

		}

		virtual ~FVirtualLoopTraceProvider() = default;
		virtual UE::Trace::IAnalyzer* ConstructAnalyzer(TraceServices::IAnalysisSession& InSession) override;

		static FName GetName_Static();

	private:
		virtual void OnTimingViewTimeMarkerChanged(double TimeMarker) override;
		void CollectParamsForTimestamp(const double InTimeMarker);

		virtual bool ProcessMessages() override;

		FVirtualLoopMessages TraceMessages;
	};
} // namespace
