
#include "AtomInsightsTraceProviderBase.h"

#include "Modules/ModuleManager.h"

#include "CriWareAtomInsightsModule.h"
#include "AtomInsightsTimingViewExtender.h"

namespace Atom::Insights
{
	FTraceProviderBase::FTraceProviderBase(FName InName)
		: Name(InName)
	{
		FCriWareAtomInsightsModule& AtomInsightsModule = FCriWareAtomInsightsModule::GetChecked();
		FAtomInsightsTimingViewExtender& AtomInsightsTimingViewExtender = AtomInsightsModule.GetTimingViewExtender();
		AtomInsightsTimingViewExtender.OnTimingViewTimeMarkerChanged.AddRaw(this, &FTraceProviderBase::OnTimingViewTimeMarkerChanged);
		AtomInsightsTimingViewExtender.OnTimeControlMethodReset.AddRaw(this, &FTraceProviderBase::OnTimeControlMethodReset);
	}

	FTraceProviderBase::~FTraceProviderBase()
	{
		if (FModuleManager::Get().IsModuleLoaded("CriWareAtomInsights"))
		{
			FCriWareAtomInsightsModule& AtomInsightsModule = FCriWareAtomInsightsModule::GetChecked();
			FAtomInsightsTimingViewExtender& AtomInsightsTimingViewExtender = AtomInsightsModule.GetTimingViewExtender();
			AtomInsightsTimingViewExtender.OnTimingViewTimeMarkerChanged.RemoveAll(this);
			AtomInsightsTimingViewExtender.OnTimeControlMethodReset.RemoveAll(this);
		}
	}

	FName FTraceProviderBase::GetName() const
	{
		return Name;
	}

	FTraceProviderBase::FTraceAnalyzerBase::FTraceAnalyzerBase(TSharedRef<FTraceProviderBase> InProvider)
		: Provider(InProvider)
		, CacheManager(ICriWareAtomInsightsModule::GetChecked().GetCacheManager())
	{
	}

	void FTraceProviderBase::FTraceAnalyzerBase::OnAnalysisBegin(const FOnAnalysisContext& Context)
	{
		Provider->Reset();

		UE::Trace::IAnalyzer::FInterfaceBuilder& Builder = Context.InterfaceBuilder;
		Builder.RouteEvent(RouteID_ChannelAnnounce, "Trace", "ChannelAnnounce");
		Builder.RouteEvent(RouteID_ChannelToggle, "Trace", "ChannelToggle");
	}

	bool FTraceProviderBase::FTraceAnalyzerBase::OnEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context)
	{
#if WITH_EDITOR
		if (ShouldIgnoreNewEvents())
		{
			return true;
		}
#endif // WITH_EDITOR

		switch (RouteId)
		{
		case RouteID_ChannelAnnounce:
		{
			return HandleChannelAnnounceEvent(RouteId, Style, Context);
			break;
		}
		case RouteID_ChannelToggle:
			return HandleChannelToggleEvent(RouteId, Style, Context);
			break;
		default:
		{
			return OnHandleEvent(RouteId, Style, Context);
		}
		}
	}

	bool FTraceProviderBase::FTraceAnalyzerBase::HandleChannelAnnounceEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context)
	{
		if (AtomChannelID.IsSet() && AtomMixerChannelID.IsSet())
		{
			return OnEventSuccess(RouteId, Style, Context);
		}

		const UE::Trace::IAnalyzer::FEventData& EventData = Context.EventData;

		FString ChannelName;
		EventData.GetString("Name", ChannelName);

		if (!AtomChannelID.IsSet() && ChannelName.Compare("Atom") == 0)
		{
			AtomChannelID = EventData.GetValue<uint32>("Id");
		}
		else if (!AtomMixerChannelID.IsSet() && ChannelName.Compare("AtomMixer") == 0)
		{
			AtomMixerChannelID = EventData.GetValue<uint32>("Id");
		}

		return OnEventSuccess(RouteId, Style, Context);
	}

	bool FTraceProviderBase::FTraceAnalyzerBase::HandleChannelToggleEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context)
	{
		if (!AtomChannelID.IsSet() || !AtomMixerChannelID.IsSet())
		{
			return OnEventSuccess(RouteId, Style, Context);
		}

		const bool bPrevAtomChannelIsEnabled = bAtomChannelIsEnabled;
		const bool bPrevAtomMixerChannelIsEnabled = bAtomMixerChannelIsEnabled;

		const UE::Trace::IAnalyzer::FEventData& EventData = Context.EventData;
		const uint32 ToggledChannelID = EventData.GetValue<uint32>("Id");
		if (ToggledChannelID == AtomChannelID.GetValue())
		{
			bAtomChannelIsEnabled = EventData.GetValue<bool>("IsEnabled");
		}
		else if (ToggledChannelID == AtomMixerChannelID.GetValue())
		{
			bAtomMixerChannelIsEnabled = EventData.GetValue<bool>("IsEnabled");
		}

		const bool bChannelStateHasBeenChanged = bAtomChannelIsEnabled != bPrevAtomChannelIsEnabled || bAtomMixerChannelIsEnabled != bPrevAtomMixerChannelIsEnabled;
		const bool bProviderRequiresRefresh = bAtomChannelIsEnabled && bAtomMixerChannelIsEnabled && bChannelStateHasBeenChanged;

		if (bProviderRequiresRefresh)
		{
			if (IsInGameThread())
			{
				Provider->OnTraceChannelsEnabled();
			}
			else
			{
				ExecuteOnGameThread(TEXT("FTraceProviderBase::FTraceAnalyzerBase::::OnTraceChannelsEnabled"), [Provider = Provider] { Provider->OnTraceChannelsEnabled(); });
			}
		}

		return OnEventSuccess(RouteId, Style, Context);
	}

	bool FTraceProviderBase::FTraceAnalyzerBase::OnEventSuccess(uint16 RouteID, EStyle Style, const FOnEventContext& Context)
	{
		++(Provider->LastMessageID);
		return true;
	}

	bool FTraceProviderBase::FTraceAnalyzerBase::OnEventFailure(uint16 RouteID, EStyle Style, const FOnEventContext& Context)
	{
		++(Provider->LastMessageID);

		const FString ProviderName = Provider->GetName().ToString();
		constexpr bool bEventSucceeded = false;
		ensureAlwaysMsgf(bEventSucceeded, TEXT("'%s' TraceProvider's Analyzer message with RouteID '%u' event not handled"), *ProviderName, RouteID);
		return bEventSucceeded;
	}

	bool FTraceProviderBase::FTraceAnalyzerBase::ShouldIgnoreNewEvents() const
	{
		return Provider->GetMessageCacheAndProcessingStatus() == ECacheAndProcess::None;
	}

	bool FTraceProviderBase::FTraceAnalyzerBase::ShouldProcessNewEvents() const
	{
		return Provider->GetMessageCacheAndProcessingStatus() == ECacheAndProcess::Latest;
	}

	bool FTraceProviderBase::IsMessageProcessingPaused() const
	{
#if WITH_EDITOR
		return GetMessageCacheAndProcessingStatus() != ECacheAndProcess::Latest;
#else
		return false;
#endif // WITH_EDITOR
	}

	ECacheAndProcess FTraceProviderBase::GetMessageCacheAndProcessingStatus() const
	{
		const FCriWareAtomInsightsModule& CriWareAtomInsightsModule = FCriWareAtomInsightsModule::GetChecked();
		return CriWareAtomInsightsModule.GetTimingViewExtender().GetMessageCacheAndProcessingStatus();
	}

	void FTraceProviderBase::ResetMessageProcessType()
	{
		FCriWareAtomInsightsModule& CriWareAtomInsightsModule = FCriWareAtomInsightsModule::GetChecked();
		CriWareAtomInsightsModule.GetTimingViewExtender().ResetMessageProcessType();
	}
} // namespace
