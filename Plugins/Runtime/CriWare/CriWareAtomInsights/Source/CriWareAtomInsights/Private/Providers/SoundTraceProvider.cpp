
#include "Providers/SoundTraceProvider.h"

#include "Async/ParallelFor.h"
#include "Trace/Analyzer.h"
#include "TraceServices/Model/AnalysisSession.h"

#include "CriWareAtomInsightsModule.h"
#include "Cache/AtomInsightsCacheManager.h"
#include "Settings/AtomSoundDashboardSettings.h"

#define LOCTEXT_NAMESPACE "AtomInsights"

namespace Atom::Insights
{
	namespace FSoundTraceProviderPrivate
	{
		const FString SoundCueDisplayName			{ LOCTEXT("AtomDashboard_Sounds_EntryType_SoundCues", "Sound Cues").ToString() };
		const FString SoundWaveDisplayName			{ LOCTEXT("AtomDashboard_Sounds_EntryType_SoundWaves", "Sound Waves").ToString() };
		const FString ExternalSourceDisplayName		{ LOCTEXT("AtomDashboard_Sounds_EntryType_ExtrenalSources", "Extrenal Sources").ToString() };
		const FString ProceduralSourceDisplayName	{ LOCTEXT("AtomDashboard_Sounds_EntryType_ProceduralSources", "Procedural Sources").ToString() };
		const FString UncategorizedSoundName		{ LOCTEXT("AtomDashboard_Sounds_EntryType_UncategorizedSound", "Others").ToString() };

		FSoundDashboardEntry& CastEntry(IDashboardDataTreeViewEntry& InData)
		{
			return static_cast<FSoundDashboardEntry&>(InData);
		};

		FString GetEntryTypeDisplayName(const ESoundDashboardEntryType EntryType)
		{
			switch (EntryType)
			{
				case ESoundDashboardEntryType::SoundCue:
					return SoundCueDisplayName;
				case ESoundDashboardEntryType::SoundWave:
					return SoundWaveDisplayName;
				case ESoundDashboardEntryType::ExternalSource:
					return ExternalSourceDisplayName;
				case ESoundDashboardEntryType::ProceduralSource:
					return ProceduralSourceDisplayName;
			}

			return UncategorizedSoundName;
		}

		bool EntryTypeHasSoundPlaybackEntries(const ESoundDashboardEntryType EntryType)
		{
			switch (EntryType)
			{
				case ESoundDashboardEntryType::SoundCue:
					return true;

				case ESoundDashboardEntryType::ProceduralSource:
				case ESoundDashboardEntryType::ExternalSource:
				case ESoundDashboardEntryType::SoundWave:
					return false;
				}

			return true;
		}

		FDataPoint PeekLastValue(const ::Audio::TCircularAudioBuffer<FDataPoint>& ParameterBuffer, const float DefaultReturn = 0.0f)
		{
			if (ParameterBuffer.Num() == 0)
			{
				return { 0.0, DefaultReturn };
			}

			const ::Audio::DisjointedArrayView<const FDataPoint> DataPointsDisjointedArrayView = ParameterBuffer.PeekInPlace(ParameterBuffer.Num());
			return DataPointsDisjointedArrayView.FirstBuffer.Last();
		}

		void UpdateParameterEntry(const FSoundParameterMessage& Msg, const float DataPoint, float& OutDataPoint, ::Audio::TCircularAudioBuffer<FDataPoint>& OutDataRange, TArray<int32, TInlineAllocator<64>>& OutEntriesWithPoppedDataPoints)
		{
			if (!OutEntriesWithPoppedDataPoints.Contains(Msg.PlaybackInstancePlayOrder))
			{
				OutDataRange.Pop(OutDataRange.Num());
				OutEntriesWithPoppedDataPoints.Add(Msg.PlaybackInstancePlayOrder);
			}

			OutDataPoint = DataPoint;
			OutDataRange.Push({ Msg.Timestamp, DataPoint });
		}

		//////////////////////////////////////////////////////////////////////////////////////////////////////////////
		// Finds an Active Sound entry inside a Category entry
		void FindActiveSoundEntryInCategory(const TSharedPtr<FSoundDashboardEntry>* CategoryEntry, const uint32 ActiveSoundPlayOrder, TSharedPtr<FSoundDashboardEntry>& OutActiveSoundEntry)
		{
			OutActiveSoundEntry = nullptr;
			if (CategoryEntry == nullptr || !CategoryEntry->IsValid())
			{
				return;
			}

			TSharedPtr<IDashboardDataTreeViewEntry>* ActiveSoundEntry = CategoryEntry->Get()->Children.FindByPredicate([ActiveSoundPlayOrder](TSharedPtr<IDashboardDataTreeViewEntry> ChildEntry)
				{
					FSoundDashboardEntry& NewEntry = CastEntry(*ChildEntry.Get());
					return NewEntry.ActiveSoundPlayOrder == ActiveSoundPlayOrder;
				});

			if (ActiveSoundEntry == nullptr || !ActiveSoundEntry->IsValid())
			{
				return;
			}

			OutActiveSoundEntry = StaticCastSharedPtr<FSoundDashboardEntry>(*ActiveSoundEntry);
		}

		//////////////////////////////////////////////////////////////////////////////////////////////////////////////
				// Will return either the Active Sound entry or the child SoundPlayback entry depending on the sound's EntryType
		FSoundDashboardEntry* FindPlaybackEntryInActiveSound(const uint32 SoundPlaybackPlayOrder, const TSharedPtr<FSoundDashboardEntry>* ActiveSoundEntry)
		{
			if (ActiveSoundEntry == nullptr || !ActiveSoundEntry->IsValid())
			{
				return nullptr;
			}

			if (!EntryTypeHasSoundPlaybackEntries((*ActiveSoundEntry)->EntryType))
			{
				return ActiveSoundEntry->Get();
			}

			for (TSharedPtr<IDashboardDataTreeViewEntry> SoundPlaybackEntry : (*ActiveSoundEntry)->Children)
			{
				if (SoundPlaybackEntry == nullptr || !SoundPlaybackEntry.IsValid())
				{
					continue;
				}

				FSoundDashboardEntry* SoundPlaybackEntryCast = static_cast<FSoundDashboardEntry*>(SoundPlaybackEntry.Get());
				if (SoundPlaybackEntryCast->PlaybackInstancePlayOrder == SoundPlaybackPlayOrder)
				{
					return SoundPlaybackEntryCast;
				}
			}

			return nullptr;
		}

	}

	FSoundTraceProvider::FSoundTraceProvider()
		: TRuntimeDataMapTraceProvider<ESoundDashboardEntryType, TSharedPtr<FSoundDashboardEntry>>(GetName_Static())
	{
#if WITH_EDITOR
		OnReadSettingsHandle = FAtomSoundDashboardSettings::OnReadSettings.AddLambda([this](const FAtomSoundDashboardSettings& InSettings)
		{
			DashboardTimeoutTime = static_cast<double>(InSettings.StoppedSoundTimeoutTime);
		});
#endif
	}

	FSoundTraceProvider::~FSoundTraceProvider()
	{
#if WITH_EDITOR
		FAtomSoundDashboardSettings::OnReadSettings.Remove(OnReadSettingsHandle);
#endif
	}

	FName FSoundTraceProvider::GetName_Static()
	{
		static const FLazyName SoundTraceProviderName = "AtomSoundProvider";
		return SoundTraceProviderName;
	}

	UE::Trace::IAnalyzer* FSoundTraceProvider::ConstructAnalyzer(TraceServices::IAnalysisSession& InSession)
	{
		class FSoundTraceAnalyzer : public FTraceAnalyzerBase
		{
		public:
			FSoundTraceAnalyzer(TSharedRef<FSoundTraceProvider> InProvider, TraceServices::IAnalysisSession& InSession)
				: FTraceAnalyzerBase(InProvider)
				, Session(InSession)
			{
			}

			virtual void OnAnalysisBegin(const FOnAnalysisContext& Context) override
			{
				FTraceAnalyzerBase::OnAnalysisBegin(Context);

				UE::Trace::IAnalyzer::FInterfaceBuilder& Builder = Context.InterfaceBuilder;

				Builder.RouteEvent(RouteId_ActiveSoundStart,		"CriWareAtom", "SoundStart");
				Builder.RouteEvent(RouteId_SoundPlaybackStart,		"CriWareAtom", "SoundPlaybackStart");
				Builder.RouteEvent(RouteId_SoundIsAlivePing,		"CriWareAtom", "SoundIsAlivePing");
				Builder.RouteEvent(RouteId_SoundPlaybackIsAlivePing,"CriWareAtom", "SoundPlaybackIsAlivePing");
				Builder.RouteEvent(RouteId_Stop,					"CriWareAtom", "SoundStop");
				Builder.RouteEvent(RouteId_Priority,				"CriWareAtom", "SoundPriority");
				Builder.RouteEvent(RouteId_Distance,				"CriWareAtom", "SoundDistance");
				Builder.RouteEvent(RouteId_DistanceAttenuation,		"CriWareAtom", "SoundDistanceAttenuation");
				Builder.RouteEvent(RouteId_Filters,					"CriWareAtom", "SoundSourceFilters");
				Builder.RouteEvent(RouteId_Amplitude,				"CriWareAtom", "SoundSourceEnvelope");
				Builder.RouteEvent(RouteId_Volume,					"CriWareAtom", "SoundVolume");
				Builder.RouteEvent(RouteId_Pitch,					"CriWareAtom", "SoundPitch");
				Builder.RouteEvent(RouteId_RelativeRenderCost,		"CriWareAtom", "SoundRelativeRenderCost");
			}

			virtual bool OnHandleEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context) override
			{
				LLM_SCOPE_BYNAME(TEXT("Insights/Atom::FSoundTraceAnalyzer"));

				FSoundMessages& Messages = GetProvider<FSoundTraceProvider>().TraceMessages;

				switch (RouteId)
				{
					case RouteId_ActiveSoundStart:
					{
						CacheMessage<FSoundStartMessage>(Context, Messages.ActiveSoundStartMessages);
						break;
					}

					case RouteId_SoundPlaybackStart:
					{
						CacheMessage<FSoundPlaybackStartMessage>(Context, Messages.SoundPlaybackStartMessages);
						break;
					}

					case RouteId_SoundIsAlivePing:
					{
						CacheMessage<FSoundIsAlivePingMessage>(Context, Messages.ActiveSoundIsAlivePingMessages);
						break;
					}

					case RouteId_SoundPlaybackIsAlivePing:
					{
						CacheMessage<FSoundPlaybackIsAlivePingMessage>(Context, Messages.SoundPlaybackIsAlivePingMessages);
						break;
					}

					case RouteId_Stop:
					{
						CacheMessage<FSoundStopMessage>(Context, Messages.StopMessages);
						break;
					}

					case RouteId_Priority:
					{
						CacheMessage<FSoundPriorityMessage>(Context, Messages.PriorityMessages);
						break;
					}

					case RouteId_Distance:
					{
						CacheMessage<FSoundDistanceMessage>(Context, Messages.DistanceMessages);
						break;
					}

					case RouteId_DistanceAttenuation:
					{
						CacheMessage<FSoundDistanceAttenuationMessage>(Context, Messages.DistanceAttenuationMessages);
						break;
					}

					case RouteId_Filters:
					{
						CacheMessage<FSoundLPFFreqMessage>(Context, Messages.LPFFreqMessages);
						CacheMessage<FSoundHPFFreqMessage>(Context, Messages.HPFFreqMessages);

						break;
					}

					case RouteId_Amplitude:
					{
						CacheMessage<FSoundEnvelopeMessage>(Context, Messages.AmplitudeMessages);
						break;
					}

					case RouteId_Volume:
					{
						CacheMessage<FSoundVolumeMessage>(Context, Messages.VolumeMessages);
						break;
					}

					case RouteId_Pitch:
					{
						CacheMessage<FSoundPitchMessage>(Context, Messages.PitchMessages);
						break;
					}

					case RouteId_RelativeRenderCost:
					{
						CacheMessage<FSoundRelativeRenderCostMessage>(Context, Messages.RelativeRenderCostMessages);
						break;
					}

					default:
					{
						return OnEventFailure(RouteId, Style, Context);
					}
				}

				const double Timestamp = Context.EventTime.AsSeconds(Context.EventData.GetValue<uint64>("Timestamp"));

				{
					TraceServices::FAnalysisSessionEditScope SessionEditScope(Session);
					Session.UpdateDurationSeconds(Timestamp);
				}

				return OnEventSuccess(RouteId, Style, Context);
			}

		private:
			enum : uint16
			{
				RouteId_ActiveSoundStart,
				RouteId_SoundPlaybackStart,
				RouteId_SoundIsAlivePing,
				RouteId_SoundPlaybackIsAlivePing,
				RouteId_Stop,
				RouteId_Priority,
				RouteId_Distance,
				RouteId_DistanceAttenuation,
				RouteId_Filters,
				RouteId_Amplitude,
				RouteId_Volume,
				RouteId_Pitch,
				RouteId_RelativeRenderCost
			};

			TraceServices::IAnalysisSession& Session;
		};

		ActiveSoundToEntryKeysMap.Empty();
		EntriesTimingOut.Empty();
		SoundsStoppedBeforeStart.Empty();
		PlottingSoundEntries.Empty();

		return new FSoundTraceAnalyzer(AsShared(), InSession);
	}

	bool FSoundTraceProvider::ProcessMessages()
	{
		using namespace FSoundTraceProviderPrivate;

		// Helper lambdas
		TSharedPtr<FSoundDashboardEntry> ActiveSoundEntryReturn = nullptr;
		auto GetActiveSoundEntryFromActiveStartMessage = [this, &ActiveSoundEntryReturn](const FSoundStartMessage& Msg) -> TSharedPtr<FSoundDashboardEntry>*
		{
			ActiveSoundEntryReturn = nullptr;

			GetOrCreateActiveSoundEntry(Msg, ActiveSoundEntryReturn);
			return &ActiveSoundEntryReturn;
		};

		TSharedPtr<FSoundDashboardEntry> AlivePingSoundEntryReturn = nullptr;
		auto CreateAndGetActiveSoundEntryFromPingIfNotFound = [this, &AlivePingSoundEntryReturn](const FSoundIsAlivePingMessage& Msg) -> TSharedPtr<FSoundDashboardEntry>*
		{
			AlivePingSoundEntryReturn = nullptr;

			CreateAndGetActiveSoundEntryIfNotFound(Msg, AlivePingSoundEntryReturn);

			return &AlivePingSoundEntryReturn;
		};

		TSharedPtr<FSoundDashboardEntry> SoundPlaybackActiveEntryReturn = nullptr;
		auto GetActiveSoundEntryFromSoundPlaybackStartMessage = [this, &SoundPlaybackActiveEntryReturn](const FSoundPlaybackStartMessage& Msg) -> TSharedPtr<FSoundDashboardEntry>*
		{
			SoundPlaybackActiveEntryReturn = nullptr;

			GetActiveSoundEntryFromIDs(Msg.ActiveSoundPlayOrder, SoundPlaybackActiveEntryReturn);
			return &SoundPlaybackActiveEntryReturn;
		};

		TSharedPtr<FSoundDashboardEntry> ParamReturn = nullptr;
		auto GetActiveSoundEntryFromParameterMessage = [this, &ParamReturn](const FSoundParameterMessage& Msg) -> TSharedPtr<FSoundDashboardEntry>*
		{
			ParamReturn = nullptr;

			GetActiveSoundEntryFromIDs(Msg.ActiveSoundPlayOrder, ParamReturn);
			return &ParamReturn;
		};

		TSharedPtr<FSoundDashboardEntry> SoundEntryReturn = nullptr;
		auto GetSoundEntryFromStopMessage = [this, &SoundEntryReturn](const FSoundStopMessage& Msg) -> TSharedPtr<FSoundDashboardEntry>*
		{
			SoundEntryReturn = nullptr;

			GetActiveSoundEntryFromIDs(Msg.ActiveSoundPlayOrder, SoundEntryReturn);
			return &SoundEntryReturn;
		};

		auto ProcessStartMessage = [this](const FSoundStartMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			if (OutActiveSoundEntry == nullptr || !OutActiveSoundEntry->IsValid())
			{
				return;
			}

			FSoundDashboardEntry& ActiveSoundEntryRef = *OutActiveSoundEntry->Get();
			ActiveSoundEntryRef.SetName(*Msg.Name);
			ActiveSoundEntryRef.EntryType = Msg.EntryType;
			ActiveSoundEntryRef.CategoryName = FText::FromString(FSoundTraceProviderPrivate::GetEntryTypeDisplayName(Msg.EntryType));
			ActiveSoundEntryRef.ActiveSoundPlayOrder = Msg.ActiveSoundPlayOrder;

			if (PlottingSoundEntries.Contains(ActiveSoundEntryRef.GetEntryID()))
			{
				ActiveSoundEntryRef.bIsPlotActive = true;
			}

			ActiveSoundEntryRef.ActorLabel = FText::FromString(*Msg.ActorLabel);
		};

		auto ProcessSoundPlaybackStartMessage = [this](const FSoundPlaybackStartMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			if (OutActiveSoundEntry == nullptr || !OutActiveSoundEntry->IsValid() || !FSoundTraceProviderPrivate::EntryTypeHasSoundPlaybackEntries((*OutActiveSoundEntry)->EntryType))
			{
				return;
			}

			// Avoid creating duplicate entries
			const bool bEntryExists = (*OutActiveSoundEntry)->Children.ContainsByPredicate([&Msg](const TSharedPtr<IDashboardDataTreeViewEntry>& ChildEntry)
			{
				return ChildEntry.IsValid() && Msg.PlaybackInstancePlayOrder == CastEntry(*ChildEntry).PlaybackInstancePlayOrder;
			});

			if (bEntryExists)
			{
				return;
			}
			
			TSharedPtr<FSoundDashboardEntry> SoundPlaybackEntry = MakeShared<FSoundDashboardEntry>();
			SoundPlaybackEntry->RuntimeID = Msg.RuntimeID;
			SoundPlaybackEntry->PlaybackInstancePlayOrder = Msg.PlaybackInstancePlayOrder;
			SoundPlaybackEntry->ActiveSoundPlayOrder = Msg.ActiveSoundPlayOrder;
			SoundPlaybackEntry->Timestamp = Msg.Timestamp;
			SoundPlaybackEntry->SetName(*Msg.Name);
			SoundPlaybackEntry->EntryType = Msg.EntryType;
			SoundPlaybackEntry->CategoryName = FText::FromString(FSoundTraceProviderPrivate::GetEntryTypeDisplayName(Msg.EntryType));
			SoundPlaybackEntry->PinnedEntryType = (*OutActiveSoundEntry)->PinnedEntryType;
			SoundPlaybackEntry->ActorLabel = FText::FromString(*Msg.ActorLabel);

			if (PlottingSoundEntries.Contains(SoundPlaybackEntry->GetEntryID()))
			{
				SoundPlaybackEntry->bIsPlotActive = true;
			}

			(*OutActiveSoundEntry)->Children.Add(SoundPlaybackEntry);
		};

		// Process messages
		ProcessMessageQueue<FSoundStartMessage>(TraceMessages.ActiveSoundStartMessages, GetActiveSoundEntryFromActiveStartMessage,
		[this, &ProcessStartMessage](const FSoundStartMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			ProcessStartMessage(Msg, OutActiveSoundEntry);

		});

		ProcessMessageQueue<FSoundPlaybackStartMessage>(TraceMessages.SoundPlaybackStartMessages, GetActiveSoundEntryFromSoundPlaybackStartMessage,
		[this, &ProcessSoundPlaybackStartMessage](const FSoundPlaybackStartMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			ProcessSoundPlaybackStartMessage(Msg, OutActiveSoundEntry);

		});

		ProcessMessageQueue<FSoundIsAlivePingMessage>(TraceMessages.ActiveSoundIsAlivePingMessages, CreateAndGetActiveSoundEntryFromPingIfNotFound,
		[this, &ProcessStartMessage](const FSoundIsAlivePingMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			ProcessStartMessage(Msg, OutActiveSoundEntry);

		});

		ProcessMessageQueue<FSoundPlaybackIsAlivePingMessage>(TraceMessages.SoundPlaybackIsAlivePingMessages, GetActiveSoundEntryFromSoundPlaybackStartMessage,
		[this, &ProcessSoundPlaybackStartMessage](const FSoundPlaybackIsAlivePingMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			ProcessSoundPlaybackStartMessage(Msg, OutActiveSoundEntry);
			
		});

		TArray<int32, TInlineAllocator<64>> EntriesWithPoppedDataPoints;

		ProcessMessageQueue<FSoundPriorityMessage>(TraceMessages.PriorityMessages, GetActiveSoundEntryFromParameterMessage,
		[this, &EntriesWithPoppedDataPoints](const FSoundPriorityMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			FSoundDashboardEntry* SoundEntry = FSoundTraceProviderPrivate::FindPlaybackEntryInActiveSound(Msg.PlaybackInstancePlayOrder, OutActiveSoundEntry);
			if (SoundEntry == nullptr)
			{
				return;
			}

			FSoundTraceProviderPrivate::UpdateParameterEntry(Msg, Msg.Priority, SoundEntry->PriorityDataPoint, SoundEntry->PriorityDataRange, EntriesWithPoppedDataPoints);
		});
		EntriesWithPoppedDataPoints.Reset();

		ProcessMessageQueue<FSoundDistanceMessage>(TraceMessages.DistanceMessages, GetActiveSoundEntryFromParameterMessage,
		[this, &EntriesWithPoppedDataPoints](const FSoundDistanceMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			FSoundDashboardEntry* SoundEntry = FSoundTraceProviderPrivate::FindPlaybackEntryInActiveSound(Msg.PlaybackInstancePlayOrder, OutActiveSoundEntry);
			if (SoundEntry == nullptr)
			{
				return;
			}

			FSoundTraceProviderPrivate::UpdateParameterEntry(Msg, Msg.Distance, SoundEntry->DistanceDataPoint, SoundEntry->DistanceDataRange, EntriesWithPoppedDataPoints);
		});
		EntriesWithPoppedDataPoints.Reset();

		ProcessMessageQueue<FSoundDistanceAttenuationMessage>(TraceMessages.DistanceAttenuationMessages, GetActiveSoundEntryFromParameterMessage,
		[this, &EntriesWithPoppedDataPoints](const FSoundDistanceAttenuationMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			FSoundDashboardEntry* SoundEntry = FSoundTraceProviderPrivate::FindPlaybackEntryInActiveSound(Msg.PlaybackInstancePlayOrder, OutActiveSoundEntry);
			if (SoundEntry == nullptr)
			{
				return;
			}

			FSoundTraceProviderPrivate::UpdateParameterEntry(Msg, Msg.DistanceAttenuation, SoundEntry->DistanceAttenuationDataPoint, SoundEntry->DistanceAttenuationDataRange, EntriesWithPoppedDataPoints);
		});
		EntriesWithPoppedDataPoints.Reset();

		ProcessMessageQueue<FSoundLPFFreqMessage>(TraceMessages.LPFFreqMessages, GetActiveSoundEntryFromParameterMessage,
		[this, &EntriesWithPoppedDataPoints](const FSoundLPFFreqMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			FSoundDashboardEntry* SoundEntry = FSoundTraceProviderPrivate::FindPlaybackEntryInActiveSound(Msg.PlaybackInstancePlayOrder, OutActiveSoundEntry);
			if (SoundEntry == nullptr)
			{
				return;
			}

			FSoundTraceProviderPrivate::UpdateParameterEntry(Msg, Msg.LPFFrequency, SoundEntry->LPFFreqDataPoint, SoundEntry->LPFFreqDataRange, EntriesWithPoppedDataPoints);
		});
		EntriesWithPoppedDataPoints.Reset();

		ProcessMessageQueue<FSoundHPFFreqMessage>(TraceMessages.HPFFreqMessages, GetActiveSoundEntryFromParameterMessage,
		[this, &EntriesWithPoppedDataPoints](const FSoundHPFFreqMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			FSoundDashboardEntry* SoundEntry = FSoundTraceProviderPrivate::FindPlaybackEntryInActiveSound(Msg.PlaybackInstancePlayOrder, OutActiveSoundEntry);
			if (SoundEntry == nullptr)
			{
				return;
			}

			FSoundTraceProviderPrivate::UpdateParameterEntry(Msg, Msg.HPFFrequency, SoundEntry->HPFFreqDataPoint, SoundEntry->HPFFreqDataRange, EntriesWithPoppedDataPoints);
		});
		EntriesWithPoppedDataPoints.Reset();

		ProcessMessageQueue<FSoundEnvelopeMessage>(TraceMessages.AmplitudeMessages, GetActiveSoundEntryFromParameterMessage,
		[this, &EntriesWithPoppedDataPoints](const FSoundEnvelopeMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			FSoundDashboardEntry* SoundEntry = FSoundTraceProviderPrivate::FindPlaybackEntryInActiveSound(Msg.PlaybackInstancePlayOrder, OutActiveSoundEntry);
			if (SoundEntry == nullptr)
			{
				return;
			}

			FSoundTraceProviderPrivate::UpdateParameterEntry(Msg, Msg.Envelope, SoundEntry->AmplitudeDataPoint, SoundEntry->AmplitudeDataRange, EntriesWithPoppedDataPoints);
		});
		EntriesWithPoppedDataPoints.Reset();

		ProcessMessageQueue<FSoundVolumeMessage>(TraceMessages.VolumeMessages, GetActiveSoundEntryFromParameterMessage,
		[this, &EntriesWithPoppedDataPoints](const FSoundVolumeMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			FSoundDashboardEntry* SoundEntry = FSoundTraceProviderPrivate::FindPlaybackEntryInActiveSound(Msg.PlaybackInstancePlayOrder, OutActiveSoundEntry);
			if (SoundEntry == nullptr)
			{
				return;
			}

			FSoundTraceProviderPrivate::UpdateParameterEntry(Msg, Msg.Volume, SoundEntry->VolumeDataPoint, SoundEntry->VolumeDataRange, EntriesWithPoppedDataPoints);
		});
		EntriesWithPoppedDataPoints.Reset();

		ProcessMessageQueue<FSoundPitchMessage>(TraceMessages.PitchMessages, GetActiveSoundEntryFromParameterMessage,
		[this, &EntriesWithPoppedDataPoints](const FSoundPitchMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			FSoundDashboardEntry* SoundEntry = FSoundTraceProviderPrivate::FindPlaybackEntryInActiveSound(Msg.PlaybackInstancePlayOrder, OutActiveSoundEntry);
			if (SoundEntry == nullptr)
			{
				return;
			}

			FSoundTraceProviderPrivate::UpdateParameterEntry(Msg, Msg.Pitch, SoundEntry->PitchDataPoint, SoundEntry->PitchDataRange, EntriesWithPoppedDataPoints);
		});
		EntriesWithPoppedDataPoints.Reset();

		ProcessMessageQueue<FSoundRelativeRenderCostMessage>(TraceMessages.RelativeRenderCostMessages, GetActiveSoundEntryFromParameterMessage,
		[this, &EntriesWithPoppedDataPoints](const FSoundRelativeRenderCostMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{
			FSoundDashboardEntry* SoundEntry = FSoundTraceProviderPrivate::FindPlaybackEntryInActiveSound(Msg.PlaybackInstancePlayOrder, OutActiveSoundEntry);
			if (SoundEntry == nullptr)
			{
				return;
			}

			FSoundTraceProviderPrivate::UpdateParameterEntry(Msg, Msg.RelativeRenderCost, SoundEntry->RelativeRenderCostDataPoint, SoundEntry->RelativeRenderCostDataRange, EntriesWithPoppedDataPoints);
		});
		EntriesWithPoppedDataPoints.Reset();

		ProcessMessageQueue<FSoundStopMessage>(TraceMessages.StopMessages, GetSoundEntryFromStopMessage,
		[this](const FSoundStopMessage& Msg, const TSharedPtr<FSoundDashboardEntry>* OutActiveSoundEntry)
		{

			if (OutActiveSoundEntry && OutActiveSoundEntry->IsValid())
			{
				if ((*OutActiveSoundEntry)->Timestamp < Msg.Timestamp)
				{
					const double TimeoutTimestamp = FPlatformTime::Seconds() + DashboardTimeoutTime;

					(*OutActiveSoundEntry)->TimeoutTimestamp = TimeoutTimestamp;
					for (TSharedPtr<IDashboardDataTreeViewEntry> ChildEntry : (*OutActiveSoundEntry)->Children)
					{
						FSoundDashboardEntry& SoundPlaybackEntry = FSoundTraceProviderPrivate::CastEntry(*ChildEntry.Get());
						SoundPlaybackEntry.TimeoutTimestamp = TimeoutTimestamp;

						if (SoundPlaybackEntry.bIsPlotActive)
						{
							PlottingSoundEntries.FindOrAdd(SoundPlaybackEntry.GetEntryID());
						}
						else if (PlottingSoundEntries.Contains(SoundPlaybackEntry.GetEntryID()))
						{
							PlottingSoundEntries.Remove(SoundPlaybackEntry.GetEntryID());
						}
					}

					EntriesTimingOut.Push(SoundMessageIDs{ Msg.RuntimeID, Msg.ActiveSoundPlayOrder });

					// Cache the bIsPlotActive flag in case this sound returns in future
					if ((*OutActiveSoundEntry)->bIsPlotActive)
					{
						PlottingSoundEntries.FindOrAdd((*OutActiveSoundEntry)->GetEntryID());
					}
					else if (PlottingSoundEntries.Contains((*OutActiveSoundEntry)->GetEntryID()))
					{
						PlottingSoundEntries.Remove((*OutActiveSoundEntry)->GetEntryID());
					}
				}
			}
			else
			{
				// Keep track of any messages that have sent stop but no start message
				// In rare cases these can be processed out of order
				SoundsStoppedBeforeStart.Add(Msg.ActiveSoundPlayOrder);
			}
		});

		UpdateAggregateActiveSoundData();

		return true;
	}

	bool FSoundTraceProvider::ProcessManuallyUpdatedEntries()
	{
		// Timeout old dashboard entries
		const double CurrentTimeStamp = FPlatformTime::Seconds();

		int32 NumToTrim = 0;
		for (const SoundMessageIDs SoundMessageIDs : EntriesTimingOut)
		{
			TSharedPtr<FSoundDashboardEntry> ActiveSoundEntry = nullptr;
			GetActiveSoundEntryFromIDs(SoundMessageIDs.ActiveSoundPlayOrder, ActiveSoundEntry);

			if (!ActiveSoundEntry.IsValid())
			{
				NumToTrim++;
				continue;
			}

			if (ActiveSoundEntry->TimeoutTimestamp <= CurrentTimeStamp)
			{
				RemoveActiveSoundEntry(ActiveSoundEntry);
				NumToTrim++;
			}
			else
			{
				break;
			}
		}

		if (NumToTrim > 0)
		{
			EntriesTimingOut.RemoveAt(0, NumToTrim, EAllowShrinking::No);
			return true;
		}

		return false;
	}

	void FSoundTraceProvider::GetOrCreateActiveSoundEntry(const FSoundStartMessage& Msg, TSharedPtr<FSoundDashboardEntry>& OutReturnedSoundEntry)
	{
		OutReturnedSoundEntry = nullptr;
		
		// We cannot always guarentee the order of receiving start and stop messages
		// If the stop message preceeded the start message, do not create a new entry
		if (SoundsStoppedBeforeStart.Contains(Msg.ActiveSoundPlayOrder))
		{
			SoundsStoppedBeforeStart.Remove(Msg.ActiveSoundPlayOrder);
			return;
		}

		UpdateRuntimeEntry(Msg.RuntimeID, Msg.EntryType, [this, &OutReturnedSoundEntry, &Msg](TSharedPtr<FSoundDashboardEntry>& CategoryEntry)
		{
			if (!CategoryEntry.IsValid())
			{
				CategoryEntry = MakeShared<FSoundDashboardEntry>();
				CategoryEntry->RuntimeID = Msg.RuntimeID;
				CategoryEntry->EntryType = Msg.EntryType;
				CategoryEntry->SetName(FSoundTraceProviderPrivate::GetEntryTypeDisplayName(Msg.EntryType));
				CategoryEntry->bIsCategory = true;
			}

			TSharedPtr<IDashboardDataTreeViewEntry>* ActiveSoundEntry = CategoryEntry->Children.FindByPredicate([&Msg](TSharedPtr<IDashboardDataTreeViewEntry> ChildEntry)
			{
				FSoundDashboardEntry& NewEntry = FSoundTraceProviderPrivate::CastEntry(*ChildEntry.Get());
				return NewEntry.ActiveSoundPlayOrder == Msg.ActiveSoundPlayOrder;
			});

			if (ActiveSoundEntry == nullptr || !ActiveSoundEntry->IsValid())
			{
				TSharedPtr<FSoundDashboardEntry> NewEntry = MakeShared<FSoundDashboardEntry>();
				NewEntry->RuntimeID = Msg.RuntimeID;
				NewEntry->ActiveSoundPlayOrder = Msg.ActiveSoundPlayOrder;

				CategoryEntry->Children.Add(NewEntry);

				ActiveSoundToEntryKeysMap.Add(Msg.ActiveSoundPlayOrder, SoundEntryKeys{ Msg.EntryType, Msg.RuntimeID });

				OutReturnedSoundEntry = NewEntry;
			}
			else
			{
				TSharedPtr<FSoundDashboardEntry> NewEntry = StaticCastSharedPtr<FSoundDashboardEntry>(*ActiveSoundEntry);
				if (NewEntry->TimeoutTimestamp != INVALID_TIMEOUT)
				{
					NewEntry->TimeoutTimestamp = INVALID_TIMEOUT;

					EntriesTimingOut.RemoveAll([&Msg](const SoundMessageIDs& SoundMessageIDs)
					{
						return Msg.RuntimeID == SoundMessageIDs.RuntimeID && Msg.ActiveSoundPlayOrder == SoundMessageIDs.ActiveSoundPlayOrder;
					});

					// If this entry has SoundPlaybacks, they will replay with new play order IDs, so we need to clear the old ones out
					NewEntry->Children.RemoveAll([](TSharedPtr<IDashboardDataTreeViewEntry> ChildEntry)
					{
						FSoundDashboardEntry& SoundPlaybackEntry = FSoundTraceProviderPrivate::CastEntry(*ChildEntry.Get());
						return SoundPlaybackEntry.TimeoutTimestamp != INVALID_TIMEOUT;
					});
				}
				OutReturnedSoundEntry = NewEntry;
			}

			if (OutReturnedSoundEntry == nullptr)
			{
				return;
			}

			OutReturnedSoundEntry->Timestamp = Msg.Timestamp;
		});
	}

	void FSoundTraceProvider::CreateAndGetActiveSoundEntryIfNotFound(const FSoundStartMessage& Msg, TSharedPtr<FSoundDashboardEntry>& OutReturnedSoundEntry)
	{
		OutReturnedSoundEntry = nullptr;

		GetActiveSoundEntryFromIDs(Msg.ActiveSoundPlayOrder, OutReturnedSoundEntry);
		if (!OutReturnedSoundEntry.IsValid())
		{
			GetOrCreateActiveSoundEntry(Msg, OutReturnedSoundEntry);
		}
		else
		{
			OutReturnedSoundEntry.Reset();
		}
	}

	void FSoundTraceProvider::GetActiveSoundEntryFromIDs(const uint32 ActiveSoundPlayOrder, TSharedPtr<FSoundDashboardEntry>& OutActiveSoundEntry)
	{
		const SoundEntryKeys* SoundEntryKeys = ActiveSoundToEntryKeysMap.Find(ActiveSoundPlayOrder);
		if (SoundEntryKeys == nullptr)
		{
			return;
		}

		TSharedPtr<FSoundDashboardEntry>* CategoryEntry = FindRuntimeEntry(SoundEntryKeys->RuntimeID, SoundEntryKeys->EntryType);

		FSoundTraceProviderPrivate::FindActiveSoundEntryInCategory(CategoryEntry, ActiveSoundPlayOrder, OutActiveSoundEntry);
	}

	void FSoundTraceProvider::RemoveActiveSoundEntry(TSharedPtr<FSoundDashboardEntry> OutActiveSoundEntry)
	{
		if (!OutActiveSoundEntry.IsValid())
		{
			return;
		}

		const uint32 ActiveSoundPlayOrder = OutActiveSoundEntry->ActiveSoundPlayOrder;
		const SoundEntryKeys* SoundEntryKeys = ActiveSoundToEntryKeysMap.Find(ActiveSoundPlayOrder);

		if (SoundEntryKeys == nullptr)
		{
			return;
		}

		TSharedPtr<FSoundDashboardEntry>* CategoryEntry = FindRuntimeEntry(SoundEntryKeys->RuntimeID, SoundEntryKeys->EntryType);
		if (CategoryEntry == nullptr || !CategoryEntry->IsValid())
		{
			return;
		}

		(*CategoryEntry)->Children.Remove(OutActiveSoundEntry);

		if ((*CategoryEntry)->Children.Num() == 0)
		{
			RemoveRuntimeEntry(SoundEntryKeys->RuntimeID, OutActiveSoundEntry->EntryType);
		}

		ActiveSoundToEntryKeysMap.Remove(ActiveSoundPlayOrder);
	}

	void FSoundTraceProvider::UpdateAggregateActiveSoundData()
	{
		using namespace FSoundTraceProviderPrivate;

		for (const auto& [AudioRuntimeID, DeviceData] : RuntimeDataMap)
		{
			for (const auto& [EntryType, SoundDashboardEntry] : DeviceData)
			{
				if (!SoundDashboardEntry.IsValid() || !EntryTypeHasSoundPlaybackEntries(EntryType))
				{
					continue;
				}

				for (const TSharedPtr<IDashboardDataTreeViewEntry>& ActiveSoundEntry : SoundDashboardEntry->Children)
				{
					if (ActiveSoundEntry.IsValid())
					{
						CollectAggregateData(CastEntry(*ActiveSoundEntry));
					}
				}
			}
		}
	}

	void FSoundTraceProvider::CollectAggregateData(FSoundDashboardEntry& ActiveSoundEntry)
	{
		using namespace FSoundTraceProviderPrivate;

		const int32 NumPlaybackInstances = ActiveSoundEntry.Children.Num();
		if (NumPlaybackInstances <= 0)
		{
			return;
		}

		struct FCumulativeDataPoint
		{
			float TotalAccumulationDataPoint = { 0.0f };
			int32 NumDataPoints = 0;
		};

		auto AccumulateDataPoints = [](const FCumulativeDataPoint& AccumulativeValue, const float DataPoint) -> FCumulativeDataPoint
		{
			return
			{
				AccumulativeValue.TotalAccumulationDataPoint + DataPoint,
				AccumulativeValue.NumDataPoints + 1
			};
		};

		auto AverageDataPoints = [](const FCumulativeDataPoint& DataPointsTotal) -> float
		{
			if (DataPointsTotal.NumDataPoints == 0)
			{
				return 0.0f;
			}

			return DataPointsTotal.TotalAccumulationDataPoint / static_cast<float>(DataPointsTotal.NumDataPoints);
		};

		auto AddSingleValueToBuffer = [](::Audio::TCircularAudioBuffer<FDataPoint>& To, const FDataPoint& Value)
		{
			if (To.Num() > 0)
			{
				To.Pop(1);
			}

			To.Push(Value);
		};

		float MaxVolume = 0.0f;
		float MinDistance = TNumericLimits<float>::Max();
		float MaxPriority = 0.0f;

		float AveragePeakAmp = 0.0f;
		FCumulativeDataPoint CumulativePeakAmplitude;

		float AveragePitch = 0.0f;
		FCumulativeDataPoint CumulativePitch;

		float AverageDistanceAttenuation = 0.0f;
		FCumulativeDataPoint CumulativeDistanceAttenuation;

		float AverageLPFFreq = 0.0f;
		FCumulativeDataPoint CumulativeLPFFreq;

		float AverageHPFFreq = 0.0f;
		FCumulativeDataPoint CumulativeHPFFreq;

		FCumulativeDataPoint CumulativeRelativeRenderCost;

		for (const TSharedPtr<IDashboardDataTreeViewEntry>& PlaybackInstanceEntry : ActiveSoundEntry.Children)
		{
			const FSoundDashboardEntry& PlaybackSoundEntry = CastEntry(*PlaybackInstanceEntry);

			MaxVolume = FMath::Max(MaxVolume, PlaybackSoundEntry.VolumeDataPoint);
			MinDistance = FMath::Min(MinDistance, PlaybackSoundEntry.DistanceDataPoint);
			MaxPriority = FMath::Max(MaxPriority, PlaybackSoundEntry.PriorityDataPoint);

			CumulativePeakAmplitude = AccumulateDataPoints(CumulativePeakAmplitude, PlaybackSoundEntry.AmplitudeDataPoint);
			CumulativePitch = AccumulateDataPoints(CumulativePitch, PlaybackSoundEntry.PitchDataPoint);
			CumulativeDistanceAttenuation = AccumulateDataPoints(CumulativeDistanceAttenuation, PlaybackSoundEntry.DistanceAttenuationDataPoint);
			CumulativeLPFFreq = AccumulateDataPoints(CumulativeLPFFreq, PlaybackSoundEntry.LPFFreqDataPoint);
			CumulativeHPFFreq = AccumulateDataPoints(CumulativeHPFFreq, PlaybackSoundEntry.HPFFreqDataPoint);
			CumulativeRelativeRenderCost = AccumulateDataPoints(CumulativeRelativeRenderCost, PlaybackSoundEntry.RelativeRenderCostDataPoint);
		}

		AveragePeakAmp = AverageDataPoints(CumulativePeakAmplitude);
		AveragePitch = AverageDataPoints(CumulativePitch);
		AverageDistanceAttenuation = AverageDataPoints(CumulativeDistanceAttenuation);
		AverageLPFFreq = AverageDataPoints(CumulativeLPFFreq);
		AverageHPFFreq = AverageDataPoints(CumulativeHPFFreq);

		AddSingleValueToBuffer(ActiveSoundEntry.VolumeDataRange, { ActiveSoundEntry.Timestamp, MaxVolume });
		ActiveSoundEntry.VolumeDataPoint = MaxVolume;

		AddSingleValueToBuffer(ActiveSoundEntry.DistanceDataRange, { ActiveSoundEntry.Timestamp, MinDistance });
		ActiveSoundEntry.DistanceDataPoint = MinDistance;

		AddSingleValueToBuffer(ActiveSoundEntry.DistanceAttenuationDataRange, { ActiveSoundEntry.Timestamp, AverageDistanceAttenuation });
		ActiveSoundEntry.DistanceAttenuationDataPoint = AverageDistanceAttenuation;

		AddSingleValueToBuffer(ActiveSoundEntry.LPFFreqDataRange, { ActiveSoundEntry.Timestamp, AverageLPFFreq });
		ActiveSoundEntry.LPFFreqDataPoint = AverageLPFFreq;

		AddSingleValueToBuffer(ActiveSoundEntry.HPFFreqDataRange, { ActiveSoundEntry.Timestamp, AverageHPFFreq });
		ActiveSoundEntry.HPFFreqDataPoint = AverageHPFFreq;

		AddSingleValueToBuffer(ActiveSoundEntry.PriorityDataRange, { ActiveSoundEntry.Timestamp, MaxPriority });
		ActiveSoundEntry.PriorityDataPoint = MaxPriority;

		AddSingleValueToBuffer(ActiveSoundEntry.AmplitudeDataRange, { ActiveSoundEntry.Timestamp, AveragePeakAmp });
		ActiveSoundEntry.AmplitudeDataPoint = AveragePeakAmp;

		AddSingleValueToBuffer(ActiveSoundEntry.PitchDataRange, { ActiveSoundEntry.Timestamp, AveragePitch });
		ActiveSoundEntry.PitchDataPoint = AveragePitch;

		AddSingleValueToBuffer(ActiveSoundEntry.RelativeRenderCostDataRange, { ActiveSoundEntry.Timestamp, CumulativeRelativeRenderCost.TotalAccumulationDataPoint });
		ActiveSoundEntry.RelativeRenderCostDataPoint = CumulativeRelativeRenderCost.TotalAccumulationDataPoint;
	}

	void FSoundTraceProvider::OnTimingViewTimeMarkerChanged(double TimeMarker)
	{
		using namespace FSoundTraceProviderPrivate;

		auto InitActiveSoundEntry = [this](const FSoundStartMessage& Msg, FSoundDashboardEntry& OutActiveSoundEntry)
		{
			OutActiveSoundEntry.SetName(*Msg.Name);
			OutActiveSoundEntry.EntryType = Msg.EntryType;
			OutActiveSoundEntry.bForceKeepEntryAlive = false;
			OutActiveSoundEntry.ActorLabel = FText::FromString(*Msg.ActorLabel);

			if (!OutActiveSoundEntry.bIsPlotActive)
			{
				OutActiveSoundEntry.bIsPlotActive = PlottingSoundEntries.Contains(OutActiveSoundEntry.GetEntryID());
			}
		};

		auto CreateChildEntry = [this](const FSoundPlaybackStartMessage& Msg, const TSharedPtr<FSoundDashboardEntry>& OutParentSoundEntry)
		{
			TSharedPtr<FSoundDashboardEntry> ChildEntry = MakeShared<FSoundDashboardEntry>();
			ChildEntry->RuntimeID = Msg.RuntimeID;
			ChildEntry->PlaybackInstancePlayOrder = Msg.PlaybackInstancePlayOrder;
			ChildEntry->ActiveSoundPlayOrder = Msg.ActiveSoundPlayOrder;
			ChildEntry->Timestamp = Msg.Timestamp;
			ChildEntry->SetName(*Msg.Name);
			ChildEntry->ActorLabel = FText::FromString(*Msg.ActorLabel);
			ChildEntry->EntryType = Msg.EntryType;
			ChildEntry->bForceKeepEntryAlive = false;

			if (!ChildEntry->bIsPlotActive)
			{
				ChildEntry->bIsPlotActive = PlottingSoundEntries.Contains(ChildEntry->GetEntryID());
			}

			OutParentSoundEntry->Children.Add(ChildEntry);
		};

		for (const auto& [AudioRuntimeID, DeviceData] : RuntimeDataMap)
		{
			for (const auto& [EntryType, SoundDashboardEntry] : DeviceData)
			{
				CacheIsPlottingFlagRecursive(SoundDashboardEntry);
			}
		}

		TSet<uint32> AliveActiveSoundIDs;
		TSet<uint32> AlivePlaybackInstanceIDs;

		// Collect all the start messages registered until this point in time
		auto ProcessStartMessage = [this, &AliveActiveSoundIDs, &InitActiveSoundEntry](const FSoundStartMessage& StartCachedMessage)
		{
			TSharedPtr<FSoundDashboardEntry> ActiveSoundEntry = nullptr;
			GetOrCreateActiveSoundEntry(StartCachedMessage, ActiveSoundEntry);

			if (!ActiveSoundEntry.IsValid())
			{
				return;
			}

			AliveActiveSoundIDs.Add(StartCachedMessage.ActiveSoundPlayOrder);
			InitActiveSoundEntry(StartCachedMessage, *ActiveSoundEntry);
		};

		const FAtomInsightsCacheManager& CacheManager = FCriWareAtomInsightsModule::GetChecked().GetCacheManager();
		CacheManager.IterateTo<FSoundStartMessage>(SoundMessageNames::SoundStart, TimeMarker, [&ProcessStartMessage](const FSoundStartMessage& StartCachedMessage)
		{
			ProcessStartMessage(StartCachedMessage);
		});
			
		// Collect all the is alive ping messages registered until this point in time
		auto ProcessSoundIsAlivePingMessage = [this, &AliveActiveSoundIDs, &InitActiveSoundEntry](const FSoundIsAlivePingMessage& IsAlivePingCachedMessage)
		{
			AliveActiveSoundIDs.Add(IsAlivePingCachedMessage.ActiveSoundPlayOrder);

			TSharedPtr<FSoundDashboardEntry> ActiveSoundEntry = nullptr;
			CreateAndGetActiveSoundEntryIfNotFound(IsAlivePingCachedMessage, ActiveSoundEntry);

			if (!ActiveSoundEntry.IsValid())
			{
				return;
			}

			InitActiveSoundEntry(IsAlivePingCachedMessage, *ActiveSoundEntry);
		};

		CacheManager.IterateTo<FSoundIsAlivePingMessage>(SoundMessageNames::SoundIsAlivePing, TimeMarker, [&ProcessSoundIsAlivePingMessage](const FSoundIsAlivePingMessage& IsAlivePingCachedMessage)
		{
			ProcessSoundIsAlivePingMessage(IsAlivePingCachedMessage);
		});

		////////////////////////////////////////
		// Add all SoundPlayback start messages registered until this point in time 
		auto ProcessSoundPlaybackStartMessage = [this, &AliveActiveSoundIDs, &AlivePlaybackInstanceIDs, &CreateChildEntry](const FSoundPlaybackStartMessage& SoundPlaybackStartCachedMessage)
		{
			TSharedPtr<FSoundDashboardEntry> ParentSoundEntryReturn = nullptr;
			GetActiveSoundEntryFromIDs(SoundPlaybackStartCachedMessage.ActiveSoundPlayOrder, ParentSoundEntryReturn);

			if (ParentSoundEntryReturn == nullptr || !ParentSoundEntryReturn->IsValid() || !FSoundTraceProviderPrivate::EntryTypeHasSoundPlaybackEntries(ParentSoundEntryReturn->EntryType))
			{
				return;
			}

			AliveActiveSoundIDs.Add(SoundPlaybackStartCachedMessage.ActiveSoundPlayOrder);
			AlivePlaybackInstanceIDs.Add(SoundPlaybackStartCachedMessage.PlaybackInstancePlayOrder);

			const bool bEntryExists = ParentSoundEntryReturn->Children.ContainsByPredicate([&SoundPlaybackStartCachedMessage](const TSharedPtr<IDashboardDataTreeViewEntry>& ChildEntry)
			{
				return ChildEntry.IsValid() && SoundPlaybackStartCachedMessage.PlaybackInstancePlayOrder == CastEntry(*ChildEntry).PlaybackInstancePlayOrder;
			});

			if (bEntryExists)
			{
				return;
			}

			CreateChildEntry(SoundPlaybackStartCachedMessage, ParentSoundEntryReturn);
		};

		CacheManager.IterateTo<FSoundPlaybackStartMessage>(SoundMessageNames::SoundPlaybackStart, TimeMarker, [&ProcessSoundPlaybackStartMessage](const FSoundPlaybackStartMessage& SoundPlaybackStartCachedMessage)
		{
			ProcessSoundPlaybackStartMessage(SoundPlaybackStartCachedMessage);
		});

		////////////////////////////////////////
		// Add all SoundPlayback ping messages registered until this point in time 
		auto ProcessSoundPlaybackIsAlivePingMessage = [this, &AliveActiveSoundIDs, &AlivePlaybackInstanceIDs, &CreateChildEntry](const FSoundPlaybackIsAlivePingMessage& SoundPlaybackIsAlivePingCachedMessage)
		{
			TSharedPtr<FSoundDashboardEntry> ParentSoundIsAlivePingEntryReturn = nullptr;
			GetActiveSoundEntryFromIDs(SoundPlaybackIsAlivePingCachedMessage.ActiveSoundPlayOrder, ParentSoundIsAlivePingEntryReturn);

			if (ParentSoundIsAlivePingEntryReturn == nullptr || !ParentSoundIsAlivePingEntryReturn->IsValid() || !FSoundTraceProviderPrivate::EntryTypeHasSoundPlaybackEntries(ParentSoundIsAlivePingEntryReturn->EntryType))
			{
				return;
			}

			AliveActiveSoundIDs.Add(SoundPlaybackIsAlivePingCachedMessage.ActiveSoundPlayOrder);
			AlivePlaybackInstanceIDs.Add(SoundPlaybackIsAlivePingCachedMessage.PlaybackInstancePlayOrder);

			// Avoid creating duplicate entries when receiving the IsAlivePing message
			const bool bEntryExists = ParentSoundIsAlivePingEntryReturn->Children.ContainsByPredicate([&SoundPlaybackIsAlivePingCachedMessage](const TSharedPtr<IDashboardDataTreeViewEntry>& ChildEntry)
			{
				return ChildEntry.IsValid() && SoundPlaybackIsAlivePingCachedMessage.PlaybackInstancePlayOrder == CastEntry(*ChildEntry).PlaybackInstancePlayOrder;
			});

			if (bEntryExists)
			{
				return;
			}

			CreateChildEntry(SoundPlaybackIsAlivePingCachedMessage, ParentSoundIsAlivePingEntryReturn);
		};

		CacheManager.IterateTo<FSoundPlaybackIsAlivePingMessage>(SoundMessageNames::SoundPlaybackIsAlivePing, TimeMarker, [&ProcessSoundPlaybackIsAlivePingMessage](const FSoundPlaybackIsAlivePingMessage& SoundPlaybackIsAlivePingCachedMessage)
		{
			ProcessSoundPlaybackIsAlivePingMessage(SoundPlaybackIsAlivePingCachedMessage);
		});

		// Selectively remove start messages collected in the step above by knowing which sounds were stopped.
		// With this we will know what are the active sounds at this point in time.
		auto ProcessSoundStopMessageMessage = [this, &AlivePlaybackInstanceIDs](const FSoundStopMessage& StopCachedMessage)
		{
			TSharedPtr<FSoundDashboardEntry> ActiveSoundEntry = nullptr;
			GetActiveSoundEntryFromIDs(StopCachedMessage.ActiveSoundPlayOrder, ActiveSoundEntry);

			if (ActiveSoundEntry.IsValid())
			{
				if (ActiveSoundEntry->Timestamp < StopCachedMessage.Timestamp)
				{
					if (ActiveSoundEntry->bIsPlotActive)
					{
						ActiveSoundEntry->bForceKeepEntryAlive = true;
					}
					else
					{
						// This active sound has been stopped, clean up any child playback Instance play orders
						for (auto Iter = ActiveSoundEntry->Children.CreateConstIterator(); Iter; ++Iter)
						{
							const TSharedPtr<IDashboardDataTreeViewEntry>& ChildEntry = *Iter;
							if (ChildEntry.IsValid())
							{
								AlivePlaybackInstanceIDs.Remove(CastEntry(*ChildEntry).PlaybackInstancePlayOrder);
							}
						}

						RemoveActiveSoundEntry(ActiveSoundEntry);
					}
				}
				else
				{
					// This active sound is alive, but may have virtualized/realized
					// Remove any old playback instances that are no longer alive
					for (auto Iter = ActiveSoundEntry->Children.CreateIterator(); Iter; ++Iter)
					{
						const TSharedPtr<IDashboardDataTreeViewEntry> ChildEntry = *Iter;
						if (!ChildEntry.IsValid())
						{
							Iter.RemoveCurrent();
						}
						else if (CastEntry(*ChildEntry).Timestamp < StopCachedMessage.Timestamp)
						{
							AlivePlaybackInstanceIDs.Remove(CastEntry(*ChildEntry).PlaybackInstancePlayOrder);
							Iter.RemoveCurrent();
						}
					}
				}
			}
		};
		CacheManager.IterateTo<FSoundStopMessage>(SoundMessageNames::SoundStop, TimeMarker, [&ProcessSoundStopMessageMessage](const FSoundStopMessage& StopCachedMessage)
		{
			ProcessSoundStopMessageMessage(StopCachedMessage);
		});

		TArray<uint32> ActiveSoundPlayOrderArray;
		ActiveSoundToEntryKeysMap.GetKeys(ActiveSoundPlayOrderArray);

		// Iterate through the remaining active sounds we have in the dashboard - check whether we detected a start or IsAlive ping message for that entry
		// If not, we assume this entry is no longer playing and remove it from the dashboard.
		for (int ReverseIndex = ActiveSoundPlayOrderArray.Num() - 1; ReverseIndex >= 0; --ReverseIndex)
		{
			const uint32 ActiveSoundPlayOrder = ActiveSoundPlayOrderArray[ReverseIndex];

			TSharedPtr<FSoundDashboardEntry> ActiveSoundEntry;
			GetActiveSoundEntryFromIDs(ActiveSoundPlayOrder, ActiveSoundEntry);

			if (!ActiveSoundEntry.IsValid())
			{
				continue;
			}

			if (AliveActiveSoundIDs.Contains(ActiveSoundPlayOrder))
			{
				// This active sound is alive - check it's playback instances
				for (auto Iter = ActiveSoundEntry->Children.CreateIterator(); Iter; ++Iter)
				{
					const TSharedPtr<IDashboardDataTreeViewEntry> ChildEntry = *Iter;
					if (!ChildEntry.IsValid() || !AlivePlaybackInstanceIDs.Contains(CastEntry(*ChildEntry).PlaybackInstancePlayOrder))
					{
						Iter.RemoveCurrent();
					}
				}
			}
			else
			{
				// This active sound is not alive - remove it and clean up any playback instances
				for (auto Iter = ActiveSoundEntry->Children.CreateConstIterator(); Iter; ++Iter)
				{
					const TSharedPtr<IDashboardDataTreeViewEntry> ChildEntry = *Iter;
					if (ChildEntry.IsValid())
					{
						AlivePlaybackInstanceIDs.Remove(CastEntry(*ChildEntry).PlaybackInstancePlayOrder);
					}
				}

				RemoveActiveSoundEntry(ActiveSoundEntry);
			}
		}

		CollectParamsForTimestamp(CacheManager, TimeMarker);

		// Call parent method to update LastMessageId
		FTraceProviderBase::OnTimingViewTimeMarkerChanged(TimeMarker);
	}

	void FSoundTraceProvider::OnTimeControlMethodReset()
	{
		for (const auto& [AudioRuntimeID, DeviceData] : RuntimeDataMap)
		{
			for (const auto& [EntryType, SoundDashboardEntry] : DeviceData)
			{
				CacheIsPlottingFlagRecursive(SoundDashboardEntry);
			}
		}

		Reset();
	}

	void FSoundTraceProvider::CollectParamsForTimestamp(const FAtomInsightsCacheManager& CacheManager, const double TimeMarker)
	{
		using namespace FSoundTraceProviderPrivate;

		for (const auto& [AudioRuntimeID, DeviceData] : RuntimeDataMap)
		{
			for (const auto& [EntryType, SoundDashboardEntry] : DeviceData)
			{
				ResetDataBuffersRecursive(SoundDashboardEntry);
			}
		}

		enum class ESoundParamMessageType : uint8
		{
			Priority = 0u,
			Distance,
			DistanceAttenuation,
			LPFFreq,
			HPFFreq,
			Envelope,
			Volume,
			Pitch,
			RelativeRenderCost,

			/////
			MAX
		};

		constexpr uint32 NumMessageTypesToProcess = static_cast<uint32>(ESoundParamMessageType::MAX);

		const FCriWareAtomInsightsModule& AtomInsightsModule = FCriWareAtomInsightsModule::GetChecked();
		const TRange<double> PlottingRange = AtomInsightsModule.GetTimingViewExtender().GetPlottingRange();

		// Add a small margin to either side to avoid gaps at the edges
		const double StartTime = FMath::Max(0.0f, PlottingRange.GetLowerBoundValue() - FAtomInsightsTimingViewExtender::PlottingMarginSeconds);
		const double EndTime = FMath::Max(0.0f, PlottingRange.GetUpperBoundValue() + FAtomInsightsTimingViewExtender::PlottingMarginSeconds);

		// Using ParallelFor to speed-up the cached messages retrieval, using a traditional for loop is unacceptably slower, specially in large traces.
		ParallelFor(NumMessageTypesToProcess,
		[&CacheManager, TimeMarker, StartTime, EndTime, this](const int32 Index)
		{
			switch (static_cast<ESoundParamMessageType>(Index))
			{
			case ESoundParamMessageType::Priority:
				CacheManager.IterateOverRange<FSoundPriorityMessage>(SoundMessageNames::PriorityParam, StartTime, EndTime, [this, TimeMarker](const FSoundPriorityMessage& Message)
				{
					TSharedPtr<FSoundDashboardEntry> ActiveSoundEntry;
					GetActiveSoundEntryFromIDs(Message.ActiveSoundPlayOrder, ActiveSoundEntry);
					
					if (ActiveSoundEntry.IsValid())
					{
						if (FSoundDashboardEntry* SoundEntry = FindPlaybackEntryInActiveSound(Message.PlaybackInstancePlayOrder, &ActiveSoundEntry))
						{
							SoundEntry->PriorityDataRange.Push({ Message.Timestamp, Message.Priority });
							SoundEntry->Timestamp = Message.Timestamp;

							if (Message.Timestamp <= TimeMarker)
							{
								SoundEntry->PriorityDataPoint = Message.Priority;
							}
						}
					}
				});
				break;

			case ESoundParamMessageType::Distance:
				CacheManager.IterateOverRange<FSoundDistanceMessage>(SoundMessageNames::DistanceParam, StartTime, EndTime, [this, TimeMarker](const FSoundDistanceMessage& Message)
				{
					TSharedPtr<FSoundDashboardEntry> ActiveSoundEntry;
					GetActiveSoundEntryFromIDs(Message.ActiveSoundPlayOrder, ActiveSoundEntry);

					if (ActiveSoundEntry.IsValid())
					{
						if (FSoundDashboardEntry* SoundEntry = FindPlaybackEntryInActiveSound(Message.PlaybackInstancePlayOrder, &ActiveSoundEntry))
						{
							SoundEntry->DistanceDataRange.Push({ Message.Timestamp, Message.Distance });
							SoundEntry->Timestamp = Message.Timestamp;

							if (Message.Timestamp <= TimeMarker)
							{
								SoundEntry->DistanceDataPoint = Message.Distance;
							}
						}
					}
				});
				break;

			case ESoundParamMessageType::DistanceAttenuation:
				CacheManager.IterateOverRange<FSoundDistanceAttenuationMessage>(SoundMessageNames::DistanceAttenuationParam, StartTime, EndTime, [this, TimeMarker](const FSoundDistanceAttenuationMessage& Message)
				{
					TSharedPtr<FSoundDashboardEntry> ActiveSoundEntry;
					GetActiveSoundEntryFromIDs(Message.ActiveSoundPlayOrder, ActiveSoundEntry);

					if (ActiveSoundEntry.IsValid())
					{
						if (FSoundDashboardEntry* SoundEntry = FindPlaybackEntryInActiveSound(Message.PlaybackInstancePlayOrder, &ActiveSoundEntry))
						{
							SoundEntry->DistanceAttenuationDataRange.Push({ Message.Timestamp, Message.DistanceAttenuation });
							SoundEntry->Timestamp = Message.Timestamp;

							if (Message.Timestamp <= TimeMarker)
							{
								SoundEntry->DistanceAttenuationDataPoint = Message.DistanceAttenuation;
							}
						}
					}
				});
				break;

			case ESoundParamMessageType::LPFFreq:
				CacheManager.IterateOverRange<FSoundLPFFreqMessage>(SoundMessageNames::LPFFreqParam, StartTime, EndTime, [this, TimeMarker](const FSoundLPFFreqMessage& Message)
				{
					TSharedPtr<FSoundDashboardEntry> ActiveSoundEntry;
					GetActiveSoundEntryFromIDs(Message.ActiveSoundPlayOrder, ActiveSoundEntry);

					if (ActiveSoundEntry.IsValid())
					{
						if (FSoundDashboardEntry* SoundEntry = FindPlaybackEntryInActiveSound(Message.PlaybackInstancePlayOrder, &ActiveSoundEntry))
						{
							SoundEntry->LPFFreqDataRange.Push({ Message.Timestamp, Message.LPFFrequency });
							SoundEntry->Timestamp = Message.Timestamp;

							if (Message.Timestamp <= TimeMarker)
							{
								SoundEntry->LPFFreqDataPoint = Message.LPFFrequency;
							}
						}
					}
				});
				break;

			case ESoundParamMessageType::HPFFreq:
				CacheManager.IterateOverRange<FSoundHPFFreqMessage>(SoundMessageNames::HPFFreqParam, StartTime, EndTime, [this, TimeMarker](const FSoundHPFFreqMessage& Message)
				{
					TSharedPtr<FSoundDashboardEntry> ActiveSoundEntry;
					GetActiveSoundEntryFromIDs(Message.ActiveSoundPlayOrder, ActiveSoundEntry);

					if (ActiveSoundEntry.IsValid())
					{
						if (FSoundDashboardEntry* SoundEntry = FindPlaybackEntryInActiveSound(Message.PlaybackInstancePlayOrder, &ActiveSoundEntry))
						{
							SoundEntry->HPFFreqDataRange.Push({ Message.Timestamp, Message.HPFFrequency });
							SoundEntry->Timestamp = Message.Timestamp;

							if (Message.Timestamp <= TimeMarker)
							{
								SoundEntry->HPFFreqDataPoint = Message.HPFFrequency;
							}
						}
					}
				});
				break;

			case ESoundParamMessageType::Envelope:
				CacheManager.IterateOverRange<FSoundEnvelopeMessage>(SoundMessageNames::EnvelopeParam, StartTime, EndTime, [this, TimeMarker](const FSoundEnvelopeMessage& Message)
				{
					TSharedPtr<FSoundDashboardEntry> ActiveSoundEntry;
					GetActiveSoundEntryFromIDs(Message.ActiveSoundPlayOrder, ActiveSoundEntry);

					if (ActiveSoundEntry.IsValid())
					{
						if (FSoundDashboardEntry* SoundEntry = FindPlaybackEntryInActiveSound(Message.PlaybackInstancePlayOrder, &ActiveSoundEntry))
						{
							SoundEntry->AmplitudeDataRange.Push({ Message.Timestamp, Message.Envelope });
							SoundEntry->Timestamp = Message.Timestamp;

							if (Message.Timestamp <= TimeMarker)
							{
								SoundEntry->AmplitudeDataPoint = Message.Envelope;
							}
						}
					}
				});
				break;

			case ESoundParamMessageType::Volume:
				CacheManager.IterateOverRange<FSoundVolumeMessage>(SoundMessageNames::VolumeParam, StartTime, EndTime, [this, TimeMarker](const FSoundVolumeMessage& Message)
				{
					TSharedPtr<FSoundDashboardEntry> ActiveSoundEntry;
					GetActiveSoundEntryFromIDs(Message.ActiveSoundPlayOrder, ActiveSoundEntry);

					if (ActiveSoundEntry.IsValid())
					{
						if (FSoundDashboardEntry* SoundEntry = FindPlaybackEntryInActiveSound(Message.PlaybackInstancePlayOrder, &ActiveSoundEntry))
						{
							SoundEntry->VolumeDataRange.Push({ Message.Timestamp, Message.Volume });
							SoundEntry->Timestamp = Message.Timestamp;

							if (Message.Timestamp <= TimeMarker)
							{
								SoundEntry->VolumeDataPoint = Message.Volume;
							}
						}
					}
				});
				break;

			case ESoundParamMessageType::Pitch:
				CacheManager.IterateOverRange<FSoundPitchMessage>(SoundMessageNames::PitchParam, StartTime, EndTime, [this, TimeMarker](const FSoundPitchMessage& Message)
				{
					TSharedPtr<FSoundDashboardEntry> ActiveSoundEntry;
					GetActiveSoundEntryFromIDs(Message.ActiveSoundPlayOrder, ActiveSoundEntry);

					if (ActiveSoundEntry.IsValid())
					{
						if (FSoundDashboardEntry* SoundEntry = FindPlaybackEntryInActiveSound(Message.PlaybackInstancePlayOrder, &ActiveSoundEntry))
						{
							SoundEntry->PitchDataRange.Push({ Message.Timestamp, Message.Pitch });
							SoundEntry->Timestamp = Message.Timestamp;

							if (Message.Timestamp <= TimeMarker)
							{
								SoundEntry->PitchDataPoint = Message.Pitch;
							}
						}
					}
				});
				break;

			case ESoundParamMessageType::RelativeRenderCost:
				CacheManager.IterateOverRange<FSoundRelativeRenderCostMessage>(SoundMessageNames::RelativeRenderCostParam, StartTime, EndTime, [this, TimeMarker](const FSoundRelativeRenderCostMessage& Message)
				{
					TSharedPtr<FSoundDashboardEntry> ActiveSoundEntry;
					GetActiveSoundEntryFromIDs(Message.ActiveSoundPlayOrder, ActiveSoundEntry);

					if (ActiveSoundEntry.IsValid())
					{
						if (FSoundDashboardEntry* SoundEntry = FindPlaybackEntryInActiveSound(Message.PlaybackInstancePlayOrder, &ActiveSoundEntry))
						{
							SoundEntry->RelativeRenderCostDataRange.Push({ Message.Timestamp, Message.RelativeRenderCost });
							SoundEntry->Timestamp = Message.Timestamp;

							if (Message.Timestamp <= TimeMarker)
							{
								SoundEntry->RelativeRenderCostDataPoint = Message.RelativeRenderCost;
							}
						}
					}
				});
				break;

			default:
				break;
			}
		});

		UpdateAggregateActiveSoundData();

		OnProcessPlotData.Broadcast();
	}

	void FSoundTraceProvider::CacheIsPlottingFlagRecursive(const TSharedPtr<IDashboardDataTreeViewEntry>& Entry)
	{
		using namespace FSoundTraceProviderPrivate;

		if (!Entry.IsValid())
		{
			return;
		}

		FSoundDashboardEntry& SoundEntry = CastEntry(*Entry);

		// Cache the bIsPlotActive flag in case this sound returns in future
		if (SoundEntry.bIsPlotActive)
		{
			PlottingSoundEntries.FindOrAdd(SoundEntry.GetEntryID());
		}
		else if (PlottingSoundEntries.Contains(SoundEntry.GetEntryID()))
		{
			PlottingSoundEntries.Remove(SoundEntry.GetEntryID());
		}

		for (const TSharedPtr<IDashboardDataTreeViewEntry>& Child : SoundEntry.Children)
		{
			CacheIsPlottingFlagRecursive(Child);
		}
	}

	void FSoundTraceProvider::ResetDataBuffersRecursive(const TSharedPtr<IDashboardDataTreeViewEntry>& Entry)
	{
		using namespace FSoundTraceProviderPrivate;

		if (!Entry.IsValid())
		{
			return;
		}

		FSoundDashboardEntry& SoundEntry = CastEntry(*Entry);

		constexpr uint32 DataPointsCapacity = 2048u;
		SoundEntry.ResetDataBuffers(DataPointsCapacity);

		for (const TSharedPtr<IDashboardDataTreeViewEntry>& Child : SoundEntry.Children)
		{
			ResetDataBuffersRecursive(Child);
		}
	}

} // namespace

#undef LOCTEXT_NAMESPACE
