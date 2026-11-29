
#pragma once

#include "Delegates/Delegate.h"
#include "Math/Range.h"
#include "Templates/SharedPointer.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

class SWidget;

namespace Atom::Insights
{
	class CRI_API FAtomInsightsToolbarWidgets final
	{
	public:
		FAtomInsightsToolbarWidgets();
		~FAtomInsightsToolbarWidgets();

		TSharedRef<SWidget> MakeCacheLabelWidget();
		TSharedRef<SWidget> MakeCachePauseButtonWidget();
		TSharedRef<SWidget> MakeCacheStopButtonWidget();
		TSharedRef<SWidget> MakeCacheResumeButtonWidget();
		TSharedRef<SWidget> MakeCacheFollowButtonWidget();
		TSharedRef<SWidget> MakeCacheCurrentTimestampWidget();
		TSharedRef<SWidget> MakeCacheBeginTimestampWidget();
		TSharedRef<SWidget> MakeCacheEndTimestampWidget();
		TSharedRef<SWidget> MakeCacheSizeAndDurationWidget();
		TSharedRef<SWidget> MakeCacheNudgeBackButtonWidget();
		TSharedRef<SWidget> MakeCacheTimelineRulerWidget();
		TSharedRef<SWidget> MakeCacheNudgeForwardButtonWidget();
		TSharedRef<SWidget> MakeCacheSettingsButtonWidget();

	private:
		void InitializeDelegates();
		void DeinitializeDelegates();

		TSharedRef<SWidget> MakeCacheSettingsMenuContent();

		double GetCurrentRelativeTime() const;
		void OnAnalysisStarting(const double Timestamp);
		void OnTimingViewTimeMarkerChanged(double InTimeMarker);
		void OnTimeControlMethodReset();

		bool bIsPaused = false;
		bool bTimelineAutoScroll = true;
		bool bTimelineViewRangeSetByUser = false;
		double BeginTimestamp = 0.0;
		double PausedTimeMarker = 0.0;
		TRange<double> TimelineViewRange = TRange<double>(0.0, 10.0);

		FDelegateHandle OnAnalysisStartingHandle;
		FDelegateHandle OnTimingViewTimeMarkerChangedHandle;
		FDelegateHandle OnTimeControlMethodResetHandle;
	};
} // namespace Atom::Insights

#undef CRI_API
