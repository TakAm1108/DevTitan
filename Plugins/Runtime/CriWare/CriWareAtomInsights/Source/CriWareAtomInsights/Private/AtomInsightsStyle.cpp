
#include "AtomInsightsStyle.h"

#include "Interfaces/IPluginManager.h"
#include "Styling/AppStyle.h"
#include "Styling/SlateStyleMacros.h"
#include "Styling/SlateStyleRegistry.h"
#include "Styling/StyleColors.h"
#include "Textures/SlateIcon.h"

#define LOCTEXT_NAMESPACE "AtomInsights"

#ifdef GetTimeFormat
#undef GetTimeFormat
#endif

namespace Atom::Insights
{
	FSlateStyle& FSlateStyle::Get()
	{
		static FSlateStyle InsightsStyle;
		return InsightsStyle;
	}

	FName FSlateStyle::GetStyleName()
	{
		const FLazyName StyleName = "AtomInsights";
		return StyleName.Resolve();
	}

	FText FSlateStyle::FormatSecondsAsTime(float InTimeSec) const
	{
		return FText::Format(LOCTEXT("TimeInSecondsFormat", "{0}s"), FText::AsNumber(InTimeSec, GetTimeFormat()));
	}

	FText FSlateStyle::FormatMillisecondsAsTime(float InTimeMS) const
	{
		return FText::Format(LOCTEXT("TimeInMillisecondsFormat", "{0}ms"), FText::AsNumber(InTimeMS, GetTimeFormat()));
	}

	FText FSlateStyle::FormatMemoryAsMegabytes(const float InMemoryMB) const
	{
		return FText::Format(LOCTEXT("MemoryInMegabytesFormat", "{0}mb"), FText::AsNumber(InMemoryMB, GetMemoryFormat()));
	}

	FText FSlateStyle::FormatTimestamp(const double InSeconds) const
	{
		const double AbsSeconds = FMath::Abs(InSeconds);
		const int32 TotalSeconds = FMath::FloorToInt32(AbsSeconds);
		const int32 Hours = TotalSeconds / 3600;
		const int32 Minutes = (TotalSeconds / 60) % 60;
		const int32 Seconds = TotalSeconds % 60;
		const int32 Millis = FMath::FloorToInt32((AbsSeconds - static_cast<double>(TotalSeconds)) * 1000.0);
		const TCHAR* const Sign = (InSeconds < 0.0) ? TEXT("-") : TEXT("");
		return FText::FromString(FString::Printf(TEXT("%s%02d:%02d:%02d.%03d"), Sign, Hours, Minutes, Seconds, Millis));
	}

	const FSlateBrush& FSlateStyle::GetBrushEnsured(FName InName) const
	{
		const ISlateStyle* AtomInsightsStyle = FSlateStyleRegistry::FindSlateStyle(GetStyleName());
		if (ensureMsgf(AtomInsightsStyle, TEXT("Missing slate style '%s'"), *GetStyleName().ToString()))
		{
			const FSlateBrush* Brush = AtomInsightsStyle->GetBrush(InName);
			if (ensureMsgf(Brush, TEXT("Missing brush '%s'"), *InName.ToString()))
			{
				return *Brush;
			}
		}

		if (const FSlateBrush* NoBrush = FAppStyle::GetBrush("NoBrush"))
		{
			return *NoBrush;
		}

		return *DefaultBrush;
	}

	FSlateStyle::FSlateStyle()
		: FSlateStyleSet(GetStyleName())
	{
		SetParentStyleName("AtomEditorStyle");

		const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("CriWareAtomInsights"));
		check(Plugin.IsValid());

		SetContentRoot(Plugin->GetContentDir());
		SetCoreContentRoot(FPaths::EnginePluginsDir() / TEXT("Slate"));

		/* Atom Insights */
		// Colors
		Set("AtomInsights.Analyzers.BackgroundColor", FLinearColor(0.0075f, 0.0075f, 0.0075f, 1.0f));

		// Icons
		const FVector2D Icon12(12.0f, 12.0f);
		const FVector2D Icon16(16.0f, 16.0f);
		const FVector2D Icon20(20.0f, 20.0f);
		const FVector2D Icon24(24.0f, 24.0f);
		const FVector2D Icon64(64.0f, 64.0f);

		Set("AtomInsights.Icon",						new IMAGE_BRUSH_SVG(TEXT("Icons/audio_insights_icon"), Icon16));
		Set("AtomInsights.Icon.ClearLog",				new IMAGE_BRUSH_SVG(TEXT("Icons/audio_clear_log"), Icon20));
		Set("AtomInsights.Icon.ContentBrowser",			new IMAGE_BRUSH_SVG(TEXT("Icons/content_browser"), Icon20));
		Set("AtomInsights.Icon.Dashboard",				new IMAGE_BRUSH_SVG(TEXT("Icons/audio_dashboard"), Icon16));
		Set("AtomInsights.Icon.Event",					new IMAGE_BRUSH_SVG(TEXT("Icons/audio_event"), Icon16));
		Set("AtomInsights.Icon.Log",					new IMAGE_BRUSH_SVG(TEXT("Icons/audio_log"), Icon16));
		Set("AtomInsights.Icon.OnlyTraceAtomChannels",	new IMAGE_BRUSH_SVG(TEXT("Icons/only_trace_audio_channels"), Icon16));
		Set("AtomInsights.Icon.Open",					new IMAGE_BRUSH_SVG(TEXT("Icons/open"), Icon20));
		Set("AtomInsights.Icon.Pause",					new IMAGE_BRUSH_SVG(TEXT("Icons/pause"), Icon20));
		Set("AtomInsights.Icon.Record.Active",			new IMAGE_BRUSH_SVG(TEXT("Icons/record_active"), Icon20));
		Set("AtomInsights.Icon.Record.Inactive",		new IMAGE_BRUSH_SVG(TEXT("Icons/record_inactive"), Icon20));
		Set("AtomInsights.Icon.Settings",				new IMAGE_BRUSH_SVG(TEXT("Icons/settings"), Icon20));
		Set("AtomInsights.Icon.CacheControls.CachePause",			new IMAGE_BRUSH_SVG(TEXT("Icons/CacheControls/CachePause"), Icon20));
		Set("AtomInsights.Icon.CacheControls.CacheStop",			new IMAGE_BRUSH_SVG(TEXT("Icons/CacheControls/CacheStop"), Icon20));
		Set("AtomInsights.Icon.CacheControls.CacheResume",			new IMAGE_BRUSH_SVG(TEXT("Icons/CacheControls/CacheResume"), Icon20));
		Set("AtomInsights.Icon.CacheControls.CacheFollowPlayhead",	new IMAGE_BRUSH_SVG(TEXT("Icons/CacheControls/CacheFollowPlayhead"), Icon20));
		Set("AtomInsights.Icon.CacheControls.CacheNudgeBackward",	new IMAGE_BRUSH_SVG(TEXT("Icons/CacheControls/CacheNudgeBackward"), Icon20));
		Set("AtomInsights.Icon.CacheControls.CacheNudgeForward",	new IMAGE_BRUSH_SVG(TEXT("Icons/CacheControls/CacheNudgeForward"), Icon20));
		Set("AtomInsights.Icon.Sources",				new IMAGE_BRUSH_SVG(TEXT("Icons/audio_sources"), Icon16));
		Set("AtomInsights.Icon.Sources.Plots",			new IMAGE_BRUSH_SVG(TEXT("Icons/audio_sources_plots"), Icon20));
		Set("AtomInsights.Icon.Start.Active",			new IMAGE_BRUSH_SVG(TEXT("Icons/start_active"), Icon20));
		Set("AtomInsights.Icon.Start.Inactive",			new IMAGE_BRUSH_SVG(TEXT("Icons/start_inactive"), Icon20));
		Set("AtomInsights.Icon.Stop.Active",			new IMAGE_BRUSH_SVG(TEXT("Icons/stop_active"), Icon20));
		Set("AtomInsights.Icon.Stop.Inactive",			new IMAGE_BRUSH_SVG(TEXT("Icons/stop_inactive"), Icon20));
		Set("AtomInsights.Icon.Submix",					new IMAGE_BRUSH_SVG(TEXT("Icons/audio_submix"), Icon16));
		Set("AtomInsights.Icon.SignalFlow.Pill",			new IMAGE_BRUSH_SVG(TEXT("Icons/SignalFlow/pill"), Icon16));
		Set("AtomInsights.Icon.SignalFlow.Connected",		new IMAGE_BRUSH_SVG(TEXT("Icons/SignalFlow/pin_trigger_connected"), Icon16));
		Set("AtomInsights.Icon.SignalFlow.Disconnected",	new IMAGE_BRUSH_SVG(TEXT("Icons/SignalFlow/pin_trigger_disconnected"), Icon16));
		Set("AtomInsights.Icon.SignalFlow.AlignHorizontalTop",		new IMAGE_BRUSH_SVG(TEXT("Icons/SignalFlow/align_horizontal_top"), Icon16));
		Set("AtomInsights.Icon.SignalFlow.AlignHorizontalCenter",		new IMAGE_BRUSH_SVG(TEXT("Icons/SignalFlow/align_horizontal_center"), Icon16));
		Set("AtomInsights.Icon.SignalFlow.AlignVerticalLeft",			new IMAGE_BRUSH_SVG(TEXT("Icons/SignalFlow/align_vertical_left"), Icon16));
		Set("AtomInsights.Icon.SignalFlow.AlignVerticalCenter",		new IMAGE_BRUSH_SVG(TEXT("Icons/SignalFlow/align_vertical_center"), Icon16));
		Set("AtomInsights.Icon.SignalFlow.CenterView",					new IMAGE_BRUSH_SVG(TEXT("Icons/SignalFlow/center_view"), Icon16));
		Set("AtomInsights.Icon.SignalFlow.HighlightPath",				new IMAGE_BRUSH_SVG(TEXT("Icons/SignalFlow/highlight_path"), Icon16));
		Set("AtomInsights.Icon.SignalFlow.HorizontalFlow",				new IMAGE_BRUSH_SVG(TEXT("Icons/SignalFlow/horizontal_flow"), Icon16));
		Set("AtomInsights.Icon.SignalFlow.NodeDetails",				new IMAGE_BRUSH_SVG(TEXT("Icons/SignalFlow/node_details"), Icon16));
		Set("AtomInsights.Icon.Trace",					new IMAGE_BRUSH_SVG(TEXT("Icons/trace"), Icon16));
		Set("AtomInsights.Icon.Trace.CacheSnapshot",		new IMAGE_BRUSH_SVG(TEXT("Icons/cache_snapshot"), Icon16));
		Set("AtomInsights.Icon.Documentation",				new IMAGE_BRUSH_SVG(TEXT("Icons/documentation"), Icon16));
		Set("AtomInsights.Icon.Trace.Bookmark",			new IMAGE_BRUSH_SVG(TEXT("Icons/bookmark"), Icon16));
		Set("AtomInsights.Icon.VirtualLoop",			new IMAGE_BRUSH_SVG(TEXT("Icons/audio_virtualloop"), Icon16));
		Set("AtomInsights.Icon.Viewport",				new IMAGE_BRUSH_SVG(TEXT("Icons/viewport"), Icon16));
		Set("AtomInsights.Thumbnail",					new IMAGE_BRUSH_SVG(TEXT("Icons/audio_insights"), Icon16));

		/* Tree Dashboard */
		// Table style
		Set("AtomInsights.TreeDashboard.TableViewRow", FTableRowStyle(FAppStyle::Get().GetWidgetStyle<FTableRowStyle>("TableView.Row"))
			.SetOddRowBackgroundBrush(FSlateColorBrush(FStyleColors::Recessed))
			.SetEvenRowBackgroundBrush(FSlateColorBrush(FStyleColors::Background))
			.SetOddRowBackgroundHoveredBrush(FSlateColorBrush(FStyleColors::SelectHover))
			.SetEvenRowBackgroundHoveredBrush(FSlateColorBrush(FStyleColors::SelectHover))
		);

		/* Sound Dashboard */
		// Icons
		Set("AtomInsights.Icon.SoundDashboard.Browse",           	new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/browse"),			Icon16));
		Set("AtomInsights.Icon.SoundDashboard.Edit",             	new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/edit"),				Icon16));
		Set("AtomInsights.Icon.SoundDashboard.Filter",           	new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/filter"),			Icon16));
		Set("AtomInsights.Icon.SoundDashboard.Info",             	new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/info"),				Icon16));
		Set("AtomInsights.Icon.SoundDashboard.MetaSound",        	new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/metasound"),			Icon16));
		Set("AtomInsights.Icon.SoundDashboard.Mute",             	new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/mute"),				Icon16));
		Set("AtomInsights.Icon.SoundDashboard.Pin",              	new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/pin"),				Icon16));
		Set("AtomInsights.Icon.SoundDashboard.Plots",				new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/plots"),				Icon16));
		Set("AtomInsights.Icon.SoundDashboard.ProceduralSource",	new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/proceduralsource"),	Icon16));
		Set("AtomInsights.Icon.SoundDashboard.Reset",            	new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/reset"),				Icon16));
		Set("AtomInsights.Icon.SoundDashboard.Solo",             	new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/solo"),				Icon16));
		Set("AtomInsights.Icon.SoundDashboard.SoundCue",         	new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/soundcue"),			Icon16));
		Set("AtomInsights.Icon.SoundDashboard.SoundWave",        	new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/soundwave"),			Icon16));
		Set("AtomInsights.Icon.SoundDashboard.Tab",              	new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/tab"),				Icon16));
		Set("AtomInsights.Icon.SoundDashboard.Transparent",      	new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/transparent"),		Icon16));
		Set("AtomInsights.Icon.SoundDashboard.Visible",		  		new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/visible"),			Icon16));
		Set("AtomInsights.Icon.SoundDashboard.Invisible",			new IMAGE_BRUSH_SVG(TEXT("Icons/SoundDashboard/invisible"),			Icon16));
		
		/* Event Log */
		Set("AtomInsights.Icon.EventLog.MarkedForDelete",			new IMAGE_BRUSH_SVG(TEXT("Icons/EventLog/cache_marked_for_delete"), Icon16));

		// Category colors
		Set("AtomInsights.SoundDashboard.MetaSoundColor", FLinearColor(0.008f, 0.76f, 0.078f));
		Set("AtomInsights.SoundDashboard.SoundCueColor", FLinearColor(0.98f, 0.49f, 0.14f));
		Set("AtomInsights.SoundDashboard.SoundWaveColor", FLinearColor(0.12f, 0.093f, 0.64f));
		Set("AtomInsights.SoundDashboard.ProceduralSourceColor", FLinearColor(0.98f, 0.32f, 0.006f));
		Set("AtomInsights.SoundDashboard.ExternalSourceColor", FLinearColor(0.01f, 0.98f, 0.32f));
		Set("AtomInsights.SoundDashboard.PinnedColor", FLinearColor(0.9f, 0.9f, 0.9f));
		Set("AtomInsights.SoundDashboard.HiddenColor", FLinearColor(0.4f, 0.4f, 0.4f));

		// Mute/Solo buttons style
		const FSlateRoundedBoxBrush RoundedWhiteAlphaBrush(FLinearColor(1.0f, 1.0f, 1.0f, 0.1f), 5.0f);

		Set("AtomInsights.SoundDashboard.MuteSoloButton", FCheckBoxStyle(FAppStyle::Get().GetWidgetStyle<FCheckBoxStyle>("TransparentCheckBox"))
			.SetPadding(FMargin(5.0f, 2.0f, 5.0f, 2.0f))
			.SetCheckedHoveredImage(RoundedWhiteAlphaBrush)
			.SetUncheckedHoveredImage(RoundedWhiteAlphaBrush)
		);

		Set("AtomInsights.LeftExpandArrowToggle", FCheckBoxStyle(FAppStyle::Get().GetWidgetStyle<FCheckBoxStyle>("TransparentCheckBox"))
			.SetCheckBoxType(ESlateCheckBoxType::ToggleButton)
			.SetCheckedImage(IMAGE_BRUSH_SVG(TEXT("Icons/expand_arrow_down"), Icon12, FStyleColors::Foreground))
			.SetCheckedHoveredImage(IMAGE_BRUSH_SVG(TEXT("Icons/expand_arrow_down"), Icon12, FStyleColors::ForegroundHover))
			.SetCheckedPressedImage(IMAGE_BRUSH_SVG(TEXT("Icons/expand_arrow_down"), Icon12, FStyleColors::ForegroundHover))
			.SetUncheckedImage(IMAGE_BRUSH_SVG(TEXT("Icons/expand_arrow_left"), Icon12, FStyleColors::Foreground))
			.SetUncheckedHoveredImage(IMAGE_BRUSH_SVG(TEXT("Icons/expand_arrow_left"), Icon12, FStyleColors::ForegroundHover))
			.SetUncheckedPressedImage(IMAGE_BRUSH_SVG(TEXT("Icons/expand_arrow_left"), Icon12, FStyleColors::ForegroundHover))
		);

		Set("AtomInsights.RightExpandArrowToggle", FCheckBoxStyle(FAppStyle::Get().GetWidgetStyle<FCheckBoxStyle>("TransparentCheckBox"))
			.SetCheckBoxType(ESlateCheckBoxType::ToggleButton)
			.SetCheckedImage(IMAGE_BRUSH_SVG(TEXT("Icons/expand_arrow_down"), Icon12, FStyleColors::Foreground))
			.SetCheckedHoveredImage(IMAGE_BRUSH_SVG(TEXT("Icons/expand_arrow_down"), Icon12, FStyleColors::ForegroundHover))
			.SetCheckedPressedImage(IMAGE_BRUSH_SVG(TEXT("Icons/expand_arrow_down"), Icon12, FStyleColors::ForegroundHover))
			.SetUncheckedImage(IMAGE_BRUSH_SVG(TEXT("Icons/expand_arrow_right"), Icon12, FStyleColors::Foreground))
			.SetUncheckedHoveredImage(IMAGE_BRUSH_SVG(TEXT("Icons/expand_arrow_right"), Icon12, FStyleColors::ForegroundHover))
			.SetUncheckedPressedImage(IMAGE_BRUSH_SVG(TEXT("Icons/expand_arrow_right"), Icon12, FStyleColors::ForegroundHover))
		);

		FSlateStyleRegistry::RegisterSlateStyle(*this);
	}

	FSlateStyle::~FSlateStyle()
	{
		FSlateStyleRegistry::UnRegisterSlateStyle(*this);
	}
} // namespace

#undef LOCTEXT_NAMESPACE
