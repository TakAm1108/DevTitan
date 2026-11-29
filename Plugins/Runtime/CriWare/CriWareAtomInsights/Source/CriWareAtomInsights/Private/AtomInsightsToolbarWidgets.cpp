
#include "AtomInsightsToolbarWidgets.h"

#include "AtomInsightsStyle.h"
#include "AtomInsightsTimingViewExtender.h"
#include "AtomInsightsTraceModule.h"
#include "Brushes/SlateColorBrush.h"
#include "Cache/AtomInsightsCacheManager.h"
#include "CriWareAtomInsightsModule.h"
#include "CriWareAtomInsightsSettings.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "ICriWareAtomInsightsModule.h"
#include "Internationalization/Text.h"
#include "Runtime/Launch/Resources/Version.h"
#include "Settings/AtomCacheSettings.h"
#include "SSimpleTimeSlider.h"
#include "Styling/StyleColors.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "AtomInsights"

namespace Atom::Insights
{
	namespace ToolbarWidgetsPrivate
	{
		static const FText CachePauseTooltipText = LOCTEXT("AtomInsightsToolbar_CachePause_TooltipText", "Click to pause monitoring.\n\nDepending on your cache settings, this may also stop the cache collecting data from the current session.");
		static const FText CacheResumeTooltipText = LOCTEXT("AtomInsightsToolbar_CacheResume_TooltipText", "Click to resume monitoring.");

		static const FText FollowEnabledTooltipText = LOCTEXT("AtomInsightsToolbar_FollowEnabled_TooltipText", "Follow Cache Playhead is enabled.\n\nClick to disable. The timeline will stop following the current time.");
		static const FText FollowDisabledTooltipText = LOCTEXT("AtomInsightsToolbar_FollowDisabled_TooltipText", "Follow Cache Playhead is disabled.\n\nClick to enable. The timeline will auto-scroll to follow the current time when monitoring.");

		static const FText StopCacheTooltipText = LOCTEXT("AtomInsightsToolbar_StopCache_TooltipText", "Click to stop caching and processing new messages.");
		static const FText StopCacheActiveTooltipText = LOCTEXT("AtomInsightsToolbar_StopCacheActive_TooltipText", "Cache is stopped. No new messages are being cached or processed.");
		static const FText ResumeCacheTooltipText = LOCTEXT("AtomInsightsToolbar_ResumeCache_TooltipText", "Click to resume caching and processing new messages.");

		static const FText CacheLabelText = LOCTEXT("AtomInsightsToolbar_CacheLabel", "Cache Controls:");

		static const FText CacheSizeTooltipText = LOCTEXT("AtomInsightsToolbar_CacheStats_CacheSizeTooltip", "Cache Size");
		static const FText CacheStatsMemoryText = LOCTEXT("AtomInsightsToolbar_CacheStats_Memory", "{0} / {1}");
		static const FText CacheStatsDurationText = LOCTEXT("AtomInsightsToolbar_CacheStats_Duration", " : Duration: ");
		static const FText CacheStatsDurationValueText = LOCTEXT("AtomInsightsToolbar_CacheStats_DurationValue", "{0}s");

		static const FText CacheStatsTimestampValueText = LOCTEXT("AtomInsightsToolbar_CacheStats_TimestampValue", "{0}");
		static const FText CacheStatsCurrentTimeTooltipText = LOCTEXT("AtomInsightsToolbar_CacheStats_CurrentTimeTooltip", "Cache Playhead Time");
		static const FText CacheStatsCacheBeginTimeTooltipText = LOCTEXT("AtomInsightsToolbar_CacheStats_CacheBeginTimeTooltip", "Cache Begin Time");
		static const FText CacheStatsCacheEndTimeTooltipText = LOCTEXT("AtomInsightsToolbar_CacheStats_CacheEndTimeTooltip", "Cache End Time");

		static const FText CacheSettingsHeaderText = LOCTEXT("AtomInsightsToolbar_CacheSettings_HeaderText", "Cache Settings");
		static const FText CacheSettingsShowStatsText = LOCTEXT("AtomInsightsToolbar_CacheSettings_ShowCacheStats", "Show Cache Stats");
		static const FText CacheSettingsShowStatsTooltipText = LOCTEXT("AtomInsightsToolbar_CacheSettings_ShowCacheStatsTooltip", "Shows/Hides Cache Stats");
		static const FText CacheSettingsCacheSizeText = LOCTEXT("AtomInsightsToolbar_CacheSettings_CacheSize", "Cache Size (MB)");
		static const FText CacheSettingsCacheSizeTooltipText = LOCTEXT("AtomInsightsToolbar_CacheSettings_CacheSizeTooltip", "Maximum cache size in megabytes (default: 32). Changing this value will reset the current cache.");

		static const FText CacheSettingsNudgeStepText = LOCTEXT("AtomInsightsToolbar_CacheSettings_NudgeStep", "Cache Nudge Step (s)");
		static const FText CacheSettingsNudgeStepTooltipText = LOCTEXT("AtomInsightsToolbar_CacheSettings_NudgeStepTooltip", "Amount in seconds the cache playhead moves when nudged back or forward (default: 0.5).");

		static const FText CacheSettingsStopCacheWhenPausedText = LOCTEXT("AtomInsightsToolbar_CacheSettings_StopCacheWhenPaused", "Stop Cache When Paused");
		static const FText CacheSettingsStopCacheWhenPausedTooltipText = LOCTEXT("AtomInsightsToolbar_CacheSettings_StopCacheWhenPausedTooltip", "Controls whether the cache stops collecting new data when paused.");

		static const FText StopCacheWhenPaused_WhenMarkedForDeletionText = LOCTEXT("AtomInsightsToolbar_StopCacheWhenPaused_WhenMarkedForDeletion", "When marked for deletion");
		static const FText StopCacheWhenPaused_WhenMarkedForDeletionTooltipText = LOCTEXT("AtomInsightsToolbar_StopCacheWhenPaused_WhenMarkedForDeletionTooltip", "Stops caching new data when the cache playhead is paused in the cache region marked for deletion.");

		static const FText StopCacheWhenPaused_AlwaysText = LOCTEXT("AtomInsightsToolbar_StopCacheWhenPaused_Always", "Always");
		static const FText StopCacheWhenPaused_AlwaysTooltipText = LOCTEXT("AtomInsightsToolbar_StopCacheWhenPaused_AlwaysTooltip", "Always stops caching new data when paused.");

		static const FText StopCacheWhenPaused_NeverText = LOCTEXT("AtomInsightsToolbar_StopCacheWhenPaused_Never", "Never");
		static const FText StopCacheWhenPaused_NeverTooltipText = LOCTEXT("AtomInsightsToolbar_StopCacheWhenPaused_NeverTooltip", "Never stops caching new data. When the cache playhead is paused in the cache region being deleted, the cache will resume.");

		static const FText NudgeBackTooltipText = LOCTEXT("AtomInsightsToolbar_NudgeBack_TooltipText", "Nudge cache playhead back");
		static const FText NudgeForwardTooltipText = LOCTEXT("AtomInsightsToolbar_NudgeForward_TooltipText", "Nudge cache playhead forward");

		static const FText TimelineRulerTooltipText = LOCTEXT("AtomInsightsToolbar_TimelineRuler_TooltipText", "Timeline ruler. Click-drag handle to scrub time. Ctrl+Scroll to zoom. Right-click drag to pan.");

		static const FText CacheSettingsTooltipText = LOCTEXT("AtomInsightsToolbar_CacheSettings_TooltipText", "Cache Settings");

		double GetNudgeStepSeconds()
		{
			const TObjectPtr<const UCriWareAtomInsightsSettings> Settings = GetDefault<UCriWareAtomInsightsSettings>();
			const float RawValue = Settings ? Settings->CacheSettings.NudgeStepSeconds : FAtomCacheSettings::DefaultNudgeStepSeconds;

			return FMath::Clamp(RawValue, FAtomCacheSettings::MinNudgeStepSeconds, FAtomCacheSettings::MaxNudgeStepSeconds);
		}

		// Intentionally override SSimpleTimeSlider, as the internal Background and ScrubHandle colours/brushes are 'Editor-only'
		// Overriding here, allows our cache controls within Standalone to be rendered correctly without any missing textures
		class SAtomInsightsTimeSlider final : public SSimpleTimeSlider
		{
		public:
			void Construct(const FArguments& InArgs)
			{
				SSimpleTimeSlider::Construct(InArgs);

				// Using White base, allows for TimeSlider Background and ScrubHandle tint colour to stay visible
				static const TUniquePtr<FSlateColorBrush> BackgroundOverride = MakeUnique<FSlateColorBrush>(FStyleColors::White);
				static const TUniquePtr<FSlateColorBrush> ScrubHandleOverride = MakeUnique<FSlateColorBrush>(FLinearColor::White);

				CursorBackground = BackgroundOverride.Get();
				ScrubHandleUp    = ScrubHandleOverride.Get();
				ScrubHandleDown  = ScrubHandleOverride.Get();
			}
		};

	} // namespace ToolbarWidgetsPrivate

	FAtomInsightsToolbarWidgets::FAtomInsightsToolbarWidgets()
	{
		InitializeDelegates();
	}

	FAtomInsightsToolbarWidgets::~FAtomInsightsToolbarWidgets()
	{
		DeinitializeDelegates();
	}

	void FAtomInsightsToolbarWidgets::InitializeDelegates()
	{
		FTraceModule& TraceModule = static_cast<FTraceModule&>(FCriWareAtomInsightsModule::GetChecked().GetTraceModule());
		OnAnalysisStartingHandle = TraceModule.OnAnalysisStarting.AddRaw(this, &FAtomInsightsToolbarWidgets::OnAnalysisStarting);

		FAtomInsightsTimingViewExtender& TimingViewExtender = FCriWareAtomInsightsModule::GetChecked().GetTimingViewExtender();
		OnTimingViewTimeMarkerChangedHandle = TimingViewExtender.OnTimingViewTimeMarkerChanged.AddRaw(this, &FAtomInsightsToolbarWidgets::OnTimingViewTimeMarkerChanged);
		OnTimeControlMethodResetHandle = TimingViewExtender.OnTimeControlMethodReset.AddRaw(this, &FAtomInsightsToolbarWidgets::OnTimeControlMethodReset);
	}

	void FAtomInsightsToolbarWidgets::DeinitializeDelegates()
	{
		FTraceModule& TraceModule = static_cast<FTraceModule&>(FCriWareAtomInsightsModule::GetChecked().GetTraceModule());

		if (OnAnalysisStartingHandle.IsValid())
		{
			TraceModule.OnAnalysisStarting.Remove(OnAnalysisStartingHandle);
			OnAnalysisStartingHandle.Reset();
		}

		FAtomInsightsTimingViewExtender& TimingViewExtender = FCriWareAtomInsightsModule::GetChecked().GetTimingViewExtender();

		if (OnTimingViewTimeMarkerChangedHandle.IsValid())
		{
			TimingViewExtender.OnTimingViewTimeMarkerChanged.Remove(OnTimingViewTimeMarkerChangedHandle);
			OnTimingViewTimeMarkerChangedHandle.Reset();
		}

		if (OnTimeControlMethodResetHandle.IsValid())
		{
			TimingViewExtender.OnTimeControlMethodReset.Remove(OnTimeControlMethodResetHandle);
			OnTimeControlMethodResetHandle.Reset();
		}
	}

	double FAtomInsightsToolbarWidgets::GetCurrentRelativeTime() const
	{
		if (bIsPaused)
		{
			return PausedTimeMarker - BeginTimestamp;
		}

		if (!ICriWareAtomInsightsModule::IsLiveSession())
		{
			return 0.0;
		}

		const FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();
		return FMath::Max(0.0, CacheManager.GetCacheEndTimeStamp() - BeginTimestamp);
	}

	void FAtomInsightsToolbarWidgets::OnAnalysisStarting(const double Timestamp)
	{
#if WITH_EDITOR
		BeginTimestamp = Timestamp - GStartTime;
#else
		BeginTimestamp = 0.0;
#endif // WITH_EDITOR

		TimelineViewRange = TRange<double>(0.0, 10.0);
		bTimelineViewRangeSetByUser = false;
	}

	void FAtomInsightsToolbarWidgets::OnTimingViewTimeMarkerChanged(double InTimeMarker)
	{
		// Only center the view on the first pause, not during scrubbing
		if (!bIsPaused)
		{
			const double RelativeTime = InTimeMarker - BeginTimestamp;
			const double HalfViewSize = TimelineViewRange.Size<double>() * 0.5;
			TimelineViewRange = TRange<double>(RelativeTime - HalfViewSize, RelativeTime + HalfViewSize);
			bTimelineViewRangeSetByUser = true;
		}

		bIsPaused = true;
		PausedTimeMarker = InTimeMarker;
	}

	void FAtomInsightsToolbarWidgets::OnTimeControlMethodReset()
	{
		bIsPaused = false;
		bTimelineAutoScroll = true;
	}

	TSharedRef<SWidget> FAtomInsightsToolbarWidgets::MakeCacheLabelWidget()
	{
		using namespace ToolbarWidgetsPrivate;

		return SNew(STextBlock)
			.Justification(ETextJustify::Center)
			.Text(CacheLabelText);
	}

	TSharedRef<SWidget> FAtomInsightsToolbarWidgets::MakeCachePauseButtonWidget()
	{
		using namespace ToolbarWidgetsPrivate;

		return SNew(SButton)
			.ButtonStyle(&FAppStyle::Get().GetWidgetStyle<FButtonStyle>("SimpleButton"))
			.IsEnabled_Lambda([]()
			{
				return ICriWareAtomInsightsModule::IsLiveSession();
			})
			.ToolTipText_Lambda([this]()
			{
				return bIsPaused ? CacheResumeTooltipText : CachePauseTooltipText;
			})
			.OnClicked_Lambda([this]()
			{
				FAtomInsightsTimingViewExtender& TimingViewExtender = FCriWareAtomInsightsModule::GetChecked().GetTimingViewExtender();

				if (bIsPaused)
				{
					TimingViewExtender.ResetMessageProcessType();
				}
				else
				{
					const double PauseTime = ICriWareAtomInsightsModule::GetChecked().GetCacheManager().GetCacheEndTimeStamp();
					TimingViewExtender.SetTimeMarker(PauseTime, ESystemControllingTimeMarker::External);
				}

				return FReply::Handled();
			})
			[
				SNew(SBox)
				.HeightOverride(16.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.VAlign(VAlign_Center)
					.AutoWidth()
					[
						SNew(SImage)
						.Image(FSlateStyle::Get().GetBrush("AtomInsights.Icon.CacheControls.CachePause"))
						.ColorAndOpacity_Lambda([this]()
						{
							return bIsPaused ? FStyleColors::AccentBlue : FSlateColor::UseForeground();
						})
					]
				]
			];
	}

	TSharedRef<SWidget> FAtomInsightsToolbarWidgets::MakeCacheStopButtonWidget()
	{
		using namespace ToolbarWidgetsPrivate;

		return SNew(SButton)
			.ButtonStyle(&FAppStyle::Get().GetWidgetStyle<FButtonStyle>("SimpleButton"))
			.IsEnabled_Lambda([]()
			{
				return ICriWareAtomInsightsModule::IsLiveSession();
			})
			.ToolTipText_Lambda([this]()
			{
				const ECacheAndProcess Status = FCriWareAtomInsightsModule::GetChecked().GetTimingViewExtender().GetMessageCacheAndProcessingStatus();
				return Status == ECacheAndProcess::None ? StopCacheActiveTooltipText : StopCacheTooltipText;
			})
			.OnClicked_Lambda([]()
			{
				FAtomInsightsTimingViewExtender& TimingViewExtender = FCriWareAtomInsightsModule::GetChecked().GetTimingViewExtender();

				const double PauseTime = ICriWareAtomInsightsModule::GetChecked().GetCacheManager().GetCacheEndTimeStamp();
				TimingViewExtender.SetTimeMarker(PauseTime, ESystemControllingTimeMarker::External);
				TimingViewExtender.StopCachingAndProcessingNewMessages();

				return FReply::Handled();
			})
			[
				SNew(SBox)
				.HeightOverride(16.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.VAlign(VAlign_Center)
					.AutoWidth()
					[
						SNew(SImage)
						.Image(FSlateStyle::Get().GetBrush("AtomInsights.Icon.CacheControls.CacheStop"))
						.ColorAndOpacity_Lambda([]()
						{
							const ECacheAndProcess Status = FCriWareAtomInsightsModule::GetChecked().GetTimingViewExtender().GetMessageCacheAndProcessingStatus();
							return Status == ECacheAndProcess::None ? FStyleColors::AccentBlue : FSlateColor::UseForeground();
						})
					]
				]
			];
	}

	TSharedRef<SWidget> FAtomInsightsToolbarWidgets::MakeCacheResumeButtonWidget()
	{
		using namespace ToolbarWidgetsPrivate;

		return SNew(SButton)
			.ButtonStyle(&FAppStyle::Get().GetWidgetStyle<FButtonStyle>("SimpleButton"))
			.IsEnabled_Lambda([]()
			{
				return ICriWareAtomInsightsModule::IsLiveSession();
			})
			.ToolTipText_Lambda([this]()
			{
				return bIsPaused ? ResumeCacheTooltipText : CachePauseTooltipText;
			})
			.OnClicked_Lambda([this]()
			{
				FAtomInsightsTimingViewExtender& TimingViewExtender = FCriWareAtomInsightsModule::GetChecked().GetTimingViewExtender();

				if (bIsPaused)
				{
					TimingViewExtender.ResetMessageProcessType();
				}
				else
				{
					const double PauseTime = ICriWareAtomInsightsModule::GetChecked().GetCacheManager().GetCacheEndTimeStamp();
					TimingViewExtender.SetTimeMarker(PauseTime, ESystemControllingTimeMarker::External);
				}

				return FReply::Handled();
			})
			[
				SNew(SBox)
				.HeightOverride(16.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.VAlign(VAlign_Center)
					.AutoWidth()
					[
						SNew(SImage)
						.Image(FSlateStyle::Get().GetBrush("AtomInsights.Icon.CacheControls.CacheResume"))
						.ColorAndOpacity_Lambda([]()
						{
							const ECacheAndProcess Status = FCriWareAtomInsightsModule::GetChecked().GetTimingViewExtender().GetMessageCacheAndProcessingStatus();
							return Status == ECacheAndProcess::Latest ? FStyleColors::AccentBlue : FSlateColor::UseForeground();
						})
					]
				]
			];
	}

	TSharedRef<SWidget> FAtomInsightsToolbarWidgets::MakeCacheFollowButtonWidget()
	{
		using namespace ToolbarWidgetsPrivate;

		return SNew(SButton)
			.ButtonStyle(&FAppStyle::Get().GetWidgetStyle<FButtonStyle>("SimpleButton"))
			.Visibility_Lambda([]()
			{
				return ICriWareAtomInsightsModule::IsLiveSession() ? EVisibility::Visible : EVisibility::Collapsed;
			})
			.ToolTipText_Lambda([this]()
			{
				return bTimelineAutoScroll ? FollowEnabledTooltipText : FollowDisabledTooltipText;
			})
			.OnClicked_Lambda([this]()
			{
				bTimelineAutoScroll = !bTimelineAutoScroll;

				return FReply::Handled();
			})
			[
				SNew(SBox)
				.HeightOverride(16.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.VAlign(VAlign_Center)
					.AutoWidth()
					[
						SNew(SImage)
						.Image(FSlateStyle::Get().GetBrush("AtomInsights.Icon.CacheControls.CacheFollowPlayhead"))
						.ColorAndOpacity_Lambda([this]()
						{
							return bTimelineAutoScroll ? FStyleColors::AccentBlue : FSlateColor::UseForeground();
						})
					]
				]
			];
	}

	TSharedRef<SWidget> FAtomInsightsToolbarWidgets::MakeCacheCurrentTimestampWidget()
	{
		using namespace ToolbarWidgetsPrivate;

		return SNew(SBox)
			.MinDesiredWidth(80.0f)
			.HAlign(HAlign_Left)
			[
				SNew(SBorder)
				.BorderImage(FAppStyle::Get().GetBrush("Brushes.Recessed"))
				.Padding(FMargin(4.0f, 2.0f))
				[
					SNew(STextBlock)
					.Justification(ETextJustify::Center)
					.ColorAndOpacity(FStyleColors::AccentBlue)
					.ToolTipText(CacheStatsCurrentTimeTooltipText)
					.Text_Lambda([this]()
					{
						const double CurrentTime = GetCurrentRelativeTime();

						return FText::Format(CacheStatsTimestampValueText, FSlateStyle::Get().FormatTimestamp(CurrentTime));
					})
				]
			];
	}

	TSharedRef<SWidget> FAtomInsightsToolbarWidgets::MakeCacheBeginTimestampWidget()
	{
		using namespace ToolbarWidgetsPrivate;

		return SNew(SBox)
			.MinDesiredWidth(80.0f)
			.HAlign(HAlign_Left)
			[
				SNew(SBorder)
				.BorderImage(FAppStyle::Get().GetBrush("Brushes.Recessed"))
				.Padding(FMargin(4.0f, 2.0f))
				[
					SNew(STextBlock)
					.Justification(ETextJustify::Center)
					.ToolTipText(CacheStatsCacheBeginTimeTooltipText)
					.Text_Lambda([this]()
					{
						FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();
						const double BeginTime = CacheManager.GetCacheStartTimeStamp() - BeginTimestamp;

						return FText::Format(CacheStatsTimestampValueText, FSlateStyle::Get().FormatTimestamp(BeginTime));
					})
				]
			];
	}

	TSharedRef<SWidget> FAtomInsightsToolbarWidgets::MakeCacheEndTimestampWidget()
	{
		using namespace ToolbarWidgetsPrivate;

		return SNew(SBox)
			.MinDesiredWidth(80.0f)
			.HAlign(HAlign_Left)
			[
				SNew(SBorder)
				.BorderImage(FAppStyle::Get().GetBrush("Brushes.Recessed"))
				.Padding(FMargin(4.0f, 2.0f))
				[
					SNew(STextBlock)
					.Justification(ETextJustify::Center)
					.ToolTipText(CacheStatsCacheEndTimeTooltipText)
					.Text_Lambda([this]()
					{
						FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();
						const double EndTime = CacheManager.GetCacheEndTimeStamp() - BeginTimestamp;

						return FText::Format(CacheStatsTimestampValueText, FSlateStyle::Get().FormatTimestamp(EndTime));
					})
				]
			];
	}

	TSharedRef<SWidget> FAtomInsightsToolbarWidgets::MakeCacheSizeAndDurationWidget()
	{
		using namespace ToolbarWidgetsPrivate;

		constexpr FLinearColor CacheStatsColor(1.0f, 1.0f, 1.0f, 0.5f);

		const auto CacheStatsVisibilityLambda = []()
		{
			if (!ICriWareAtomInsightsModule::IsLiveSession())
			{
				return EVisibility::Collapsed;
			}

			if (const TObjectPtr<const UCriWareAtomInsightsSettings> Settings = GetDefault<UCriWareAtomInsightsSettings>())
			{
				const FAtomCacheSettings& CacheSettings = Settings->CacheSettings;
				return CacheSettings.bShowCacheStats ? EVisibility::Visible : EVisibility::Collapsed;
			}

			return EVisibility::Collapsed;
		};

		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			.AutoWidth()
			[
				SNew(STextBlock)
				.Justification(ETextJustify::Center)
				.ToolTipText(CacheSizeTooltipText)
				.Text_Lambda([]()
				{
					FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();
					const float CacheSizeMb = static_cast<float>(CacheManager.GetUsedCacheSize()) / static_cast<float>(1 << 20);
					const float MaxCacheSizeMb = static_cast<float>(CacheManager.GetMaxCacheSize()) / static_cast<float>(1 << 20);

					return FText::Format(CacheStatsMemoryText
										, FText::AsNumber(CacheSizeMb, FSlateStyle::Get().GetMemoryFormat())
										, FSlateStyle::Get().FormatMemoryAsMegabytes(MaxCacheSizeMb));
				})
				.Visibility_Lambda(CacheStatsVisibilityLambda)
			]

			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			.AutoWidth()
			[
				SNew(STextBlock)
				.Justification(ETextJustify::Center)
				.ColorAndOpacity(CacheStatsColor)
				.Text(CacheStatsDurationText)
				.Visibility_Lambda(CacheStatsVisibilityLambda)
			]

			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			.AutoWidth()
			[
				SNew(STextBlock)
				.Justification(ETextJustify::Center)
				.Text_Lambda([]()
				{
					FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();
					const float CacheDuration = CacheManager.GetCacheDuration();

					return FText::Format(CacheStatsDurationValueText
										, FText::AsNumber(CacheDuration, FSlateStyle::Get().GetShortTimeFormat()));
				})
				.Visibility_Lambda(CacheStatsVisibilityLambda)
			];
	}

	TSharedRef<SWidget> FAtomInsightsToolbarWidgets::MakeCacheNudgeBackButtonWidget()
	{
		using namespace ToolbarWidgetsPrivate;

		return SNew(SButton)
			.ButtonStyle(&FAppStyle::Get().GetWidgetStyle<FButtonStyle>("SimpleButton"))
			.ToolTipText(NudgeBackTooltipText)
			.IsFocusable(false)
			.OnClicked_Lambda([this]()
			{
				FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();
				FAtomInsightsTimingViewExtender& TimingViewExtender = FCriWareAtomInsightsModule::GetChecked().GetTimingViewExtender();

				const double ClampMin = CacheManager.GetCacheStartTimeStamp();
				const double CurrentTime = bIsPaused ? PausedTimeMarker : CacheManager.GetCacheEndTimeStamp();
				const double NewTime = FMath::Max(CurrentTime - GetNudgeStepSeconds(), ClampMin);

				TimingViewExtender.SetTimeMarker(NewTime, ESystemControllingTimeMarker::External);

				return FReply::Handled();
			})
			[
				SNew(SBox)
				.HeightOverride(16.0f)
				[
					SNew(SImage)
					.Image(FSlateStyle::Get().GetBrush("AtomInsights.Icon.CacheControls.CacheNudgeBackward"))
					.ColorAndOpacity(FSlateColor::UseForeground())
				]
			];
	}

	TSharedRef<SWidget> FAtomInsightsToolbarWidgets::MakeCacheNudgeForwardButtonWidget()
	{
		using namespace ToolbarWidgetsPrivate;

		return SNew(SButton)
			.ButtonStyle(&FAppStyle::Get().GetWidgetStyle<FButtonStyle>("SimpleButton"))
			.ToolTipText(NudgeForwardTooltipText)
			.IsFocusable(false)
			.OnClicked_Lambda([this]()
			{
				FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();
				FAtomInsightsTimingViewExtender& TimingViewExtender = FCriWareAtomInsightsModule::GetChecked().GetTimingViewExtender();

				const double ClampMax = CacheManager.GetCacheEndTimeStamp();
				const double CurrentTime = bIsPaused ? PausedTimeMarker : ClampMax;
				const double NewTime = FMath::Min(CurrentTime + GetNudgeStepSeconds(), ClampMax);

				TimingViewExtender.SetTimeMarker(NewTime, ESystemControllingTimeMarker::External);

				return FReply::Handled();
			})
			[
				SNew(SBox)
				.HeightOverride(16.0f)
				[
					SNew(SImage)
					.Image(FSlateStyle::Get().GetBrush("AtomInsights.Icon.CacheControls.CacheNudgeForward"))
					.ColorAndOpacity(FSlateColor::UseForeground())
				]
			];
	}

	TSharedRef<SWidget> FAtomInsightsToolbarWidgets::MakeCacheTimelineRulerWidget()
	{
		using namespace ToolbarWidgetsPrivate;

		return SNew(SBorder)
			.BorderImage(FAppStyle::Get().GetBrush("Brushes.Recessed"))
			.ToolTipText(TimelineRulerTooltipText)
			[
				SNew(SBox)
				.HeightOverride(22.0f)
				[
					SNew(SAtomInsightsTimeSlider)
					.DesiredSize(FVector2f(200.0f, 22.0f))
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8
					.OnFormatTickLabel_Lambda([](double InSeconds) { return FSlateStyle::Get().FormatTimestamp(InSeconds).ToString(); })
					.MinPixelsPerDisplayTick(10)
#endif // ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8
					.ScrubPosition_Lambda([this]() -> double
					{
						return GetCurrentRelativeTime();
					})
					.ViewRange_Lambda([this]() -> TRange<double>
					{
						if (bTimelineAutoScroll && !bIsPaused)
						{
							if (!ICriWareAtomInsightsModule::IsLiveSession())
							{
								const double TraceDuration = FCriWareAtomInsightsModule::GetChecked().GetTimingViewExtender().GetCurrentDurationSeconds();
								return TRange<double>(0.0, FMath::Max(TraceDuration, 1.0));
							}

							constexpr double DefaultViewWindow = 50.0;
							const double ViewWindow = bTimelineViewRangeSetByUser
								? TimelineViewRange.Size<double>()
								: DefaultViewWindow;
							const double CurrentTime = GetCurrentRelativeTime();
							return TRange<double>(CurrentTime - ViewWindow, CurrentTime);
						}

						return TimelineViewRange;
					})
					.ClampRange_Lambda([this]() -> TRange<double>
					{
						if (!ICriWareAtomInsightsModule::IsLiveSession())
						{
							const double TraceDuration = FCriWareAtomInsightsModule::GetChecked().GetTimingViewExtender().GetCurrentDurationSeconds();
							return TRange<double>(0.0, FMath::Max(TraceDuration, 1.0));
						}

						FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();
						const double ClampMin = CacheManager.GetCacheStartTimeStamp() - BeginTimestamp;
						const double ClampMax = CacheManager.GetCacheEndTimeStamp() - BeginTimestamp;

						if (ClampMax <= ClampMin)
						{
							return TRange<double>(0.0, 1.0);
						}

						return TRange<double>(ClampMin, ClampMax);
					})
					.AllowZoom(true)
					.AllowPan(true)
					.ClampRangeHighlightSize(1.0f)
					.ClampRangeHighlightColor(FLinearColor(0.07f, 0.50f, 0.85f, 0.3f)) // cache region highlight color
					.OnScrubPositionChanged_Lambda([this](double NewValue, bool /*bIsScrubbing*/)
					{
						const double AbsoluteTime = NewValue + BeginTimestamp;
						FAtomInsightsTimingViewExtender& TimingViewExtender = FCriWareAtomInsightsModule::GetChecked().GetTimingViewExtender();
						TimingViewExtender.SetTimeMarker(AbsoluteTime, ESystemControllingTimeMarker::External);
					})
					.OnViewRangeChanged_Lambda([this](TRange<double> NewRange)
					{
						TimelineViewRange = NewRange;
						bTimelineViewRangeSetByUser = true;
						bTimelineAutoScroll = false;
					})
				]
			];
	}

	TSharedRef<SWidget> FAtomInsightsToolbarWidgets::MakeCacheSettingsMenuContent()
	{
		using namespace ToolbarWidgetsPrivate;

		FMenuBuilder MenuBuilder(false /*bShouldCloseWindowAfterMenuSelection*/, TSharedPtr<FUICommandList>());

		if (ICriWareAtomInsightsModule::IsLiveSession())
		{
			MenuBuilder.BeginSection("AtomInsightsToolbarCacheSettingsActions", CacheSettingsHeaderText);
			{
				MenuBuilder.AddMenuEntry(
					CacheSettingsShowStatsText,
					CacheSettingsShowStatsTooltipText,
					FSlateIcon(),
					FUIAction(
						FExecuteAction::CreateLambda([]()
						{
							if (TObjectPtr<UCriWareAtomInsightsSettings> Settings = GetMutableDefault<UCriWareAtomInsightsSettings>())
							{
								FAtomCacheSettings& CacheSettings = Settings->CacheSettings;
								CacheSettings.bShowCacheStats = !CacheSettings.bShowCacheStats;
								Settings->SaveCacheSettings();
							}
						}),
						FCanExecuteAction(),
						FIsActionChecked::CreateLambda([]()
						{
							if (const TObjectPtr<const UCriWareAtomInsightsSettings> Settings = GetDefault<UCriWareAtomInsightsSettings>())
							{
								const FAtomCacheSettings& CacheSettings = Settings->CacheSettings;
								return CacheSettings.bShowCacheStats;
							}

							return false;
						})
					),
					NAME_None,
					EUserInterfaceActionType::ToggleButton
				);

				MenuBuilder.AddWidget(
					SNew(SBox)
					.WidthOverride(75.0f)
					[
						SNew(SSpinBox<uint32>)
						.MinValue(8u)
						.MaxValue(512u)
						.BroadcastValueChangesPerKey(true)
						.Value_Lambda([]() -> uint32
						{
							if (const TObjectPtr<const UCriWareAtomInsightsSettings> Settings = GetDefault<UCriWareAtomInsightsSettings>())
							{
								return Settings->CacheSettings.CacheSizeMB;
							}

							return FAtomCacheSettings::DefaultCacheSizeMB;
						})
						.OnValueChanged_Lambda([](uint32 NewValue)
						{
							if (TObjectPtr<UCriWareAtomInsightsSettings> Settings = GetMutableDefault<UCriWareAtomInsightsSettings>())
							{
								Settings->CacheSettings.CacheSizeMB = NewValue;
							}
						})
						.OnValueCommitted_Lambda([](uint32 /*NewValue*/, ETextCommit::Type)
						{
							// In-memory value is already updated per keystroke; persist to .ini on commit.
							if (TObjectPtr<UCriWareAtomInsightsSettings> Settings = GetMutableDefault<UCriWareAtomInsightsSettings>())
							{
								Settings->SaveCacheSettings();
							}
						})
						.ToolTipText(CacheSettingsCacheSizeTooltipText)
					],
					CacheSettingsCacheSizeText
				);

				MenuBuilder.AddWidget(
					SNew(SBox)
					.WidthOverride(75.0f)
					[
						SNew(SSpinBox<float>)
						.MinValue(FAtomCacheSettings::MinNudgeStepSeconds)
						.MaxValue(FAtomCacheSettings::MaxNudgeStepSeconds)
						.Delta(0.1f)
						.MinFractionalDigits(1)
						.MaxFractionalDigits(2)
						.Value_Lambda([]() -> float
						{
							if (const TObjectPtr<const UCriWareAtomInsightsSettings> Settings = GetDefault<UCriWareAtomInsightsSettings>())
							{
								return FMath::Clamp(Settings->CacheSettings.NudgeStepSeconds, FAtomCacheSettings::MinNudgeStepSeconds, FAtomCacheSettings::MaxNudgeStepSeconds);
							}

							return FAtomCacheSettings::DefaultNudgeStepSeconds;
						})
						.OnValueCommitted_Lambda([](float NewValue, ETextCommit::Type)
						{
							if (TObjectPtr<UCriWareAtomInsightsSettings> Settings = GetMutableDefault<UCriWareAtomInsightsSettings>())
							{
								Settings->CacheSettings.NudgeStepSeconds = FMath::Clamp(NewValue, FAtomCacheSettings::MinNudgeStepSeconds, FAtomCacheSettings::MaxNudgeStepSeconds);
								Settings->SaveCacheSettings();
							}
						})
						.ToolTipText(CacheSettingsNudgeStepTooltipText)
					],
					CacheSettingsNudgeStepText
				);

				MenuBuilder.AddSubMenu(
					CacheSettingsStopCacheWhenPausedText,
					CacheSettingsStopCacheWhenPausedTooltipText,
					FNewMenuDelegate::CreateLambda([](FMenuBuilder& SubMenuBuilder)
					{
						auto AddBehaviourEntry = [&SubMenuBuilder](const EStopAtomCacheWhenPausedBehaviour Behaviour, const FText& Label, const FText& Tooltip)
						{
							SubMenuBuilder.AddMenuEntry(
								Label,
								Tooltip,
								FSlateIcon(),
								FUIAction(
									FExecuteAction::CreateLambda([Behaviour]()
									{
										if (TObjectPtr<UCriWareAtomInsightsSettings> Settings = GetMutableDefault<UCriWareAtomInsightsSettings>())
										{
											Settings->CacheSettings.StopCacheWhenPausedBehaviour = Behaviour;
											Settings->SaveCacheSettings();
										}
									}),
									FCanExecuteAction(),
									FIsActionChecked::CreateLambda([Behaviour]()
									{
										if (const TObjectPtr<const UCriWareAtomInsightsSettings> Settings = GetDefault<UCriWareAtomInsightsSettings>())
										{
											return Settings->CacheSettings.StopCacheWhenPausedBehaviour == Behaviour;
										}

										return false;
									})
								),
								NAME_None,
								EUserInterfaceActionType::RadioButton
							);
						};

						AddBehaviourEntry(EStopAtomCacheWhenPausedBehaviour::WhenMarkedForDeletion, StopCacheWhenPaused_WhenMarkedForDeletionText, StopCacheWhenPaused_WhenMarkedForDeletionTooltipText);
						AddBehaviourEntry(EStopAtomCacheWhenPausedBehaviour::Always, StopCacheWhenPaused_AlwaysText, StopCacheWhenPaused_AlwaysTooltipText);
						AddBehaviourEntry(EStopAtomCacheWhenPausedBehaviour::Never, StopCacheWhenPaused_NeverText, StopCacheWhenPaused_NeverTooltipText);
					})
				);
			}

			MenuBuilder.EndSection();
		}

		return MenuBuilder.MakeWidget();
	}

	TSharedRef<SWidget> FAtomInsightsToolbarWidgets::MakeCacheSettingsButtonWidget()
	{
		using namespace ToolbarWidgetsPrivate;

		return SNew(SComboButton)
			.ComboButtonStyle(&FAppStyle::Get().GetWidgetStyle<FComboButtonStyle>("SimpleComboButton"))
			.OnGetMenuContent_Lambda([this]()
			{
				return MakeCacheSettingsMenuContent();
			})
			.OnMenuOpenChanged_Lambda([](bool bIsOpen)
			{
				// Flush in-memory changes to .ini when the menu closes (covers click-outside where commit may not fire).
				if (!bIsOpen)
				{
					if (TObjectPtr<UCriWareAtomInsightsSettings> Settings = GetMutableDefault<UCriWareAtomInsightsSettings>())
					{
						Settings->SaveCacheSettings();
					}
				}
			})
			.MenuPlacement(EMenuPlacement::MenuPlacement_ComboBoxRight)
			.HasDownArrow(false)
			.ToolTipText(CacheSettingsTooltipText)
			.ButtonContent()
			[
				SNew(SHorizontalBox)

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(5.0, 0.0f)
				[
					SNew(SImage)
					.ColorAndOpacity(FSlateColor::UseForeground())
					.Image(FSlateStyle::Get().GetBrush("AtomInsights.Icon.Settings"))
					.DesiredSizeOverride(FVector2D(16.0f, 16.0f))
				]
			];
	}
} // namespace Atom::Insights

#undef LOCTEXT_NAMESPACE
