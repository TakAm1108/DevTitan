
#include "Providers/AtomSignalFlowTraceProvider.h"

#include "Async/ParallelFor.h"
#include "Cache/AtomInsightsCacheManager.h"
#include "CriWareAtomInsightsModule.h"

namespace Atom::Insights
{
	namespace FAtomSignalFlowTraceProviderPrivate
	{
		const FName AtomRuntimeIconName = "AtomInsights.Icon.Dashboard";
		const FName AudioBusIconName = "AtomInsights.Icon";
		const FName BusIconName = "AtomInsights.Icon.Submix";
		const FName SoundIconName = "AtomInsights.Icon.Sources";
	}

	FAtomSignalFlowTraceProvider::FAtomSignalFlowTraceProvider()
		: TRuntimeDataMapTraceProvider<FSignalFlowEntryKey, TSharedPtr<FSignalFlowDashboardEntry>>(GetName_Static())
	{
	}

	FName FAtomSignalFlowTraceProvider::GetName_Static()
	{
		static const FLazyName SignalFlowTraceProviderName = "AtomSignalFlowProvider";
		return SignalFlowTraceProviderName;
	}

	void FAtomSignalFlowTraceProvider::Reset()
	{
		Super::Reset();
		OnResetGraph.Broadcast();
	}

	UE::Trace::IAnalyzer* FAtomSignalFlowTraceProvider::ConstructAnalyzer(TraceServices::IAnalysisSession& InSession)
	{
		class FAtomSignalFlowTraceAnalyzer : public FTraceAnalyzerBase
		{
		public:
			FAtomSignalFlowTraceAnalyzer(TSharedRef<FAtomSignalFlowTraceProvider> InProvider, TraceServices::IAnalysisSession& InSession)
				: FTraceAnalyzerBase(InProvider)
				, Session(InSession)
			{
			}

			virtual void OnAnalysisBegin(const FOnAnalysisContext& Context) override
			{
				FTraceAnalyzerBase::OnAnalysisBegin(Context);

				UE::Trace::IAnalyzer::FInterfaceBuilder& Builder = Context.InterfaceBuilder;

				Builder.RouteEvent(RouteId_SoundStart, "CriWareAtom", "SoundStart");
				Builder.RouteEvent(RouteId_SoundIsAlivePing, "CriWareAtom", "SoundIsAlivePing");
				Builder.RouteEvent(RouteId_SoundStop, "CriWareAtom", "SoundStop");
				Builder.RouteEvent(RouteId_SoundPlaybackStart, "CriWareAtom", "SoundPlaybackStart");
				Builder.RouteEvent(RouteId_SoundPlaybackIsAlivePing, "CriWareAtom", "SoundPlaybackIsAlivePing");
				Builder.RouteEvent(RouteId_SoundPlaybackStop, "CriWareAtom", "SoundPlaybackStop");

				Builder.RouteEvent(RouteId_BusStart, "CriWareAtom", "AudioBusStart");
				Builder.RouteEvent(RouteId_BusIsAlivePing, "CriWareAtom", "AudioBusIsAlivePing");
				Builder.RouteEvent(RouteId_BusStop, "CriWareAtom", "AudioBusStop");

				Builder.RouteEvent(RouteId_SubmixLoaded, "CriWareAtom", "SubmixLoaded");
				Builder.RouteEvent(RouteId_SubmixAlivePing, "CriWareAtom", "SubmixAlivePing");
				Builder.RouteEvent(RouteId_SubmixUnloaded, "CriWareAtom", "SubmixUnloaded");

				Builder.RouteEvent(RouteId_SoundToBusSend, "CriWareAtom", "SoundToBusSend");
				Builder.RouteEvent(RouteId_SoundToAudioBusSend, "CriWareAtom", "SoundToAudioBusSend");
				Builder.RouteEvent(RouteId_SubmixToSubmixSend, "CriWareAtom", "SubmixToSubmixSend");

				Builder.RouteEvent(RouteId_SoundEnvelope, "CriWareAtom", "SoundSourceEnvelope");
				Builder.RouteEvent(RouteId_SoundVolume, "CriWareAtom", "SoundVolume");
				Builder.RouteEvent(RouteId_SoundPitch, "CriWareAtom", "SoundPitch");
				Builder.RouteEvent(RouteId_SoundFilters, "CriWareAtom", "SoundSourceFilters");
				Builder.RouteEvent(RouteId_SoundPriority, "CriWareAtom", "SoundPriority");
				Builder.RouteEvent(RouteId_SoundDistance, "CriWareAtom", "SoundDistance");
				Builder.RouteEvent(RouteId_SoundAttenuation, "CriWareAtom", "SoundDistanceAttenuation");
				Builder.RouteEvent(RouteId_SoundRelativeRenderCost, "CriWareAtom", "SoundRelativeRenderCost");
			}

			virtual bool OnHandleEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context) override
			{
				FSignalFlowMessages& Messages = GetProvider<FAtomSignalFlowTraceProvider>().TraceMessages;

				switch (RouteId)
				{
					case RouteId_SoundStart:
					case RouteId_SoundIsAlivePing:
					{
						AddMessageToQueue<FSoundStartMessage>(Context, Messages.SoundStartMessages);
						break;
					}

					case RouteId_SoundStop:
					{
						AddMessageToQueue<FSoundStopMessage>(Context, Messages.SoundStopMessages);
						break;
					}

					case RouteId_SoundPlaybackStart:
					case RouteId_SoundPlaybackIsAlivePing:
					{
						AddMessageToQueue<FSoundPlaybackStartMessage>(Context, Messages.SoundPlaybackStartMessages);
						break;
					}

					case RouteId_SoundPlaybackStop:
					{
						CacheMessage<FSoundPlaybackStopMessage>(Context, Messages.SoundPlaybackStopMessages);
						break;
					}

					case RouteId_BusStart:
					case RouteId_BusIsAlivePing:
					{
						AddMessageToQueue<FAudioBusStartMessage>(Context, Messages.BusStartMessages);
						break;
					}

					case RouteId_BusStop:
					{
						AddMessageToQueue<FAudioBusStopMessage>(Context, Messages.BusStopMessages);
						break;
					}

					case RouteId_SubmixLoaded:
					case RouteId_SubmixAlivePing:
					{
						AddMessageToQueue<FSubmixLoadedMessage>(Context, Messages.SubmixLoadedMessages);
						break;
					}

					case RouteId_SubmixUnloaded:
					{
						AddMessageToQueue<FSubmixUnloadedMessage>(Context, Messages.SubmixUnloadedMessages);
						break;
					}

					case RouteId_SoundToBusSend:
					{
						CacheMessage<FSoundToBusSendMessage>(Context, Messages.SoundToBusSendMessages);
						break;
					}

					case RouteId_SoundToAudioBusSend:
					{
						CacheMessage<FSoundToAudioBusSendMessage>(Context, Messages.SoundToAudioBusSendMessages);
						break;
					}

					case RouteId_SubmixToSubmixSend:
					{
						CacheMessage<FSubmixToSubmixSendMessage>(Context, Messages.SubmixToSubmixSendMessages);
						break;
					}

					case RouteId_SoundEnvelope:
					{
						AddMessageToQueue<FSoundEnvelopeMessage>(Context, Messages.SoundEnvelopeMessages);
						break;
					}

					case RouteId_SoundVolume:
					{
						AddMessageToQueue<FSoundVolumeMessage>(Context, Messages.SoundVolumeMessages);
						break;
					}

					case RouteId_SoundPitch:
					{
						AddMessageToQueue<FSoundPitchMessage>(Context, Messages.SoundPitchMessages);
						break;
					}

					case RouteId_SoundFilters:
					{
						AddMessageToQueue<FSoundLPFFreqMessage>(Context, Messages.SoundLPFFreqMessages);
						AddMessageToQueue<FSoundHPFFreqMessage>(Context, Messages.SoundHPFFreqMessages);
						break;
					}

					case RouteId_SoundPriority:
					{
						AddMessageToQueue<FSoundPriorityMessage>(Context, Messages.SoundPriorityMessages);
						break;
					}

					case RouteId_SoundDistance:
					{
						AddMessageToQueue<FSoundDistanceMessage>(Context, Messages.SoundDistanceMessages);
						break;
					}

					case RouteId_SoundAttenuation:
					{
						AddMessageToQueue<FSoundDistanceAttenuationMessage>(Context, Messages.SoundAttenuationMessages);
						break;
					}

					case RouteId_SoundRelativeRenderCost:
					{
						AddMessageToQueue<FSoundRelativeRenderCostMessage>(Context, Messages.SoundRelativeRenderCostMessages);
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
				RouteId_SoundStart,
				RouteId_SoundIsAlivePing,
				RouteId_SoundStop,
				RouteId_SoundPlaybackStart,
				RouteId_SoundPlaybackIsAlivePing,
				RouteId_SoundPlaybackStop,

				RouteId_BusStart,
				RouteId_BusIsAlivePing,
				RouteId_BusStop,

				RouteId_SubmixLoaded,
				RouteId_SubmixAlivePing,
				RouteId_SubmixUnloaded,

				RouteId_SoundToBusSend,
				RouteId_SoundToAudioBusSend,
				RouteId_SubmixToSubmixSend,

				RouteId_SoundEnvelope,
				RouteId_SoundVolume,
				RouteId_SoundPitch,
				RouteId_SoundFilters,
				RouteId_SoundPriority,
				RouteId_SoundDistance,
				RouteId_SoundAttenuation,
				RouteId_SoundRelativeRenderCost
			};

			TraceServices::IAnalysisSession& Session;
		};

		return new FAtomSignalFlowTraceAnalyzer(AsShared(), InSession);
	}

	TSharedPtr<FSignalFlowDashboardEntry>* FAtomSignalFlowTraceProvider::CreateEntry(const IAtomCachedMessage& Msg, const FAtomRuntimeId RuntimeID, const ESignalFlowEntryType EntryType, const uint32 NodeID, TSet<FSignalFlowEntryKey>* OutActiveEntriesTracker)
	{
		TSharedPtr<FSignalFlowDashboardEntry>* ToReturn = nullptr;

		const FSignalFlowEntryKey EntryKey = { RuntimeID, EntryType, NodeID };

		UpdateRuntimeEntry(RuntimeID, EntryKey, [&ToReturn, &Msg, EntryType, RuntimeID, NodeID](TSharedPtr<FSignalFlowDashboardEntry>& Entry)
		{
			if (!Entry.IsValid())
			{
				Entry = MakeShared<FSignalFlowDashboardEntry>();
				Entry->SignalFlowNodeID = NodeID;
				Entry->RuntimeID = RuntimeID;
				Entry->EntryType = EntryType;
			}

			Entry->Timestamp = Msg.Timestamp;

			ToReturn = &Entry;
		});

		if (OutActiveEntriesTracker)
		{
			OutActiveEntriesTracker->Add(EntryKey);
		}

		return ToReturn;
	}

	TSharedPtr<FSignalFlowDashboardEntry>* FAtomSignalFlowTraceProvider::CreateAtomRuntimeEntry(const IAtomCachedMessage& Msg, const FAtomRuntimeId RuntimeID, TSet<FSignalFlowEntryKey>* OutActiveEntriesTracker)
	{
		TSharedPtr<FSignalFlowDashboardEntry>* RuntimeEntry = CreateEntry(Msg, RuntimeID, ESignalFlowEntryType::AtomRuntime, RuntimeID, OutActiveEntriesTracker);
		if (RuntimeEntry && RuntimeEntry->IsValid())
		{
			(*RuntimeEntry)->Name = FString::Printf(TEXT("Atom Runtime %u"), RuntimeID);
			(*RuntimeEntry)->IconName = FAtomSignalFlowTraceProviderPrivate::AtomRuntimeIconName;
		}

		return RuntimeEntry;
	}

	TSharedPtr<FSignalFlowDashboardEntry>* FAtomSignalFlowTraceProvider::CreateOwnerEntry(const FSoundStartMessage& Msg, TSet<FSignalFlowEntryKey>* OutActiveEntriesTracker)
	{
		CreateAtomRuntimeEntry(Msg, Msg.RuntimeID, OutActiveEntriesTracker);
		return CreateEntry(Msg, Msg.RuntimeID, ESignalFlowEntryType::OwnerObject, Msg.ActiveSoundPlayOrder, OutActiveEntriesTracker);
	}

	TSharedPtr<FSignalFlowDashboardEntry>* FAtomSignalFlowTraceProvider::CreateSoundSourceEntry(const FSoundPlaybackStartMessage& Msg, TSet<FSignalFlowEntryKey>* OutActiveEntriesTracker)
	{
		CreateAtomRuntimeEntry(Msg, Msg.RuntimeID, OutActiveEntriesTracker);
		return CreateEntry(Msg, Msg.RuntimeID, ESignalFlowEntryType::SoundSource, Msg.PlaybackInstancePlayOrder, OutActiveEntriesTracker);
	}

	TSharedPtr<FSignalFlowDashboardEntry>* FAtomSignalFlowTraceProvider::CreateAudioBusEntry(const FAudioBusStartMessage& Msg, TSet<FSignalFlowEntryKey>* OutActiveEntriesTracker)
	{
		CreateAtomRuntimeEntry(Msg, Msg.RuntimeID, OutActiveEntriesTracker);
		return CreateEntry(Msg, Msg.RuntimeID, ESignalFlowEntryType::AudioBus, Msg.AudioBusID, OutActiveEntriesTracker);
	}

	TSharedPtr<FSignalFlowDashboardEntry>* FAtomSignalFlowTraceProvider::CreateBusEntry(const FSubmixMessageBase& Msg, TSet<FSignalFlowEntryKey>* OutActiveEntriesTracker)
	{
		CreateAtomRuntimeEntry(Msg, Msg.RuntimeID, OutActiveEntriesTracker);
		return CreateEntry(Msg, Msg.RuntimeID, ESignalFlowEntryType::Bus, Msg.SubmixID, OutActiveEntriesTracker);
	}

	void FAtomSignalFlowTraceProvider::LinkInput(const FSignalFlowDashboardEntry& Entry, const FSignalFlowEntryKey& OutputKey, const FAtomRuntimeId RuntimeID)
	{
		if (TSharedPtr<FSignalFlowDashboardEntry>* OutputEntry = FindRuntimeEntry(RuntimeID, OutputKey))
		{
			if (OutputEntry->IsValid())
			{
				bool bIsAlreadySet = false;
				(*OutputEntry)->Inputs.FindOrAdd(Entry.GetSignalFlowEntryKey(), &bIsAlreadySet);

				if (!bIsAlreadySet)
				{
					bForceGraphRefresh = true;
				}
			}
		}
	}

	void FAtomSignalFlowTraceProvider::ProcessNewAudioBusEntry(const FAudioBusStartMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
	{
		if (OutEntry && OutEntry->IsValid())
		{
			FSignalFlowDashboardEntry& EntryRef = *OutEntry->Get();
			EntryRef.Name = Msg.Name;
			EntryRef.IconName = FAtomSignalFlowTraceProviderPrivate::AudioBusIconName;
			EntryRef.Timestamp = Msg.Timestamp;
		}
	}

	void FAtomSignalFlowTraceProvider::ProcessNewBusEntry(const FSubmixLoadedMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
	{
		ProcessNewBusEntry(Msg, Msg.Name, Msg.bIsMainSubmix, OutEntry);
	}

	void FAtomSignalFlowTraceProvider::ProcessNewBusEntry(const FSubmixAlivePingMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
	{
		ProcessNewBusEntry(Msg, Msg.Name, Msg.bIsMainSubmix, OutEntry);
	}

	void FAtomSignalFlowTraceProvider::ProcessNewBusEntry(const FSubmixMessageBase& Msg, const FString& InName, const bool bInIsMainSubmix, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
	{
		if (OutEntry && OutEntry->IsValid())
		{
			FSignalFlowDashboardEntry& EntryRef = *OutEntry->Get();
			EntryRef.Name = InName;
			EntryRef.IconName = FAtomSignalFlowTraceProviderPrivate::BusIconName;
			EntryRef.Timestamp = Msg.Timestamp;

			if (bInIsMainSubmix)
			{
				const FSignalFlowEntryKey OutputRuntimeKey = { Msg.RuntimeID, ESignalFlowEntryType::AtomRuntime, Msg.RuntimeID };
				EntryRef.Outputs.FindOrAdd(OutputRuntimeKey);
				LinkInput(EntryRef, OutputRuntimeKey, Msg.RuntimeID);
			}
		}
	}

	void FAtomSignalFlowTraceProvider::ProcessNewSoundSourceEntry(const FSoundPlaybackStartMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry, TSet<FSignalFlowEntryKey>* OutActiveEntriesTracker)
	{
		if (OutEntry && OutEntry->IsValid())
		{
			FSignalFlowDashboardEntry& EntryRef = *OutEntry->Get();
			EntryRef.Name = Msg.Name;
			EntryRef.IconName = FAtomSignalFlowTraceProviderPrivate::SoundIconName;
			EntryRef.SoundEntryType = Msg.EntryType;
			EntryRef.AudioComponentName = Msg.ComponentName.IsEmpty() ? TOptional<FString>() : Msg.ComponentName;

			TSharedPtr<FSignalFlowDashboardEntry>* OwnerObjectEntry = CreateOwnerEntry(Msg, OutActiveEntriesTracker);
			if (OwnerObjectEntry && OwnerObjectEntry->IsValid())
			{
				(*OwnerObjectEntry)->Name = Msg.ActorLabel.IsEmpty() ? Msg.Name : Msg.ActorLabel;

				LinkInput(**OwnerObjectEntry, EntryRef.GetSignalFlowEntryKey(), Msg.RuntimeID);
				(*OwnerObjectEntry)->Outputs.FindOrAdd(EntryRef.GetSignalFlowEntryKey());
			}
		}
	}

	void FAtomSignalFlowTraceProvider::ProcessStopMessage(const FAtomRuntimeId RuntimeID, const double MsgTimestamp, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry, TSet<FSignalFlowEntryKey>& OutRemovedKeys)
	{
		if (OutEntry && OutEntry->IsValid() && (*OutEntry)->Timestamp < MsgTimestamp)
		{
			const FSignalFlowEntryKey EntryKey = (*OutEntry)->GetSignalFlowEntryKey();

			OutRemovedKeys.Add(EntryKey);
			RemoveRuntimeEntry(RuntimeID, EntryKey);
		}
	}

	void FAtomSignalFlowTraceProvider::ProcessOutputSendMessage(TSharedPtr<FSignalFlowDashboardEntry>* OutEntry, const FSignalFlowEntryKey& OutputEntryKey, const float SendLevel)
	{
		if (OutEntry && OutEntry->IsValid())
		{
			if (FSignalFlowOutputData* SendData = (*OutEntry)->Outputs.Find(OutputEntryKey))
			{
				SendData->SendLevel = SendLevel;
			}
			else
			{
				(*OutEntry)->Outputs.Add(OutputEntryKey, { SendLevel });
				bForceGraphRefresh = true;
			}

			LinkInput(**OutEntry, OutputEntryKey, (*OutEntry)->RuntimeID);
		}
	}

	void FAtomSignalFlowTraceProvider::RemoveOutputSendMessage(TSharedPtr<FSignalFlowDashboardEntry>* OutEntry, const FSignalFlowEntryKey& OutputEntryKey)
	{
		if (OutEntry && OutEntry->IsValid())
		{
			if ((*OutEntry)->Outputs.Remove(OutputEntryKey) > 0)
			{
				bForceGraphRefresh = true;

				if (TSharedPtr<FSignalFlowDashboardEntry>* OutputEntry = FindRuntimeEntry((*OutEntry)->RuntimeID, OutputEntryKey))
				{
					if (OutputEntry->IsValid())
					{
						(*OutputEntry)->Inputs.Remove((*OutEntry)->GetSignalFlowEntryKey());
					}
				}
			}
		}
	}

	void FAtomSignalFlowTraceProvider::ProcessSoundToBusSendMessage(const FSoundToBusSendMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
	{
		if (!OutEntry || !OutEntry->IsValid())
		{
			return;
		}

		// The message is a full snapshot of this sender's current bus sends (re-emitted every
		// update, even when empty) rather than an incremental add/remove - so any previously
		// tracked bus output not present in it anymore is stale and must be cleared.
		TSet<FSignalFlowEntryKey> TouchedBusKeys;
		TouchedBusKeys.Reserve(Msg.SendInfos.Num());

		for (const FSignalFlowSendMessageBase::FSendInfoPair& BusSend : Msg.SendInfos)
		{
			const FSignalFlowEntryKey OutputEntryKey{ Msg.RuntimeID, ESignalFlowEntryType::Bus, BusSend.ReceiverID };
			TouchedBusKeys.Add(OutputEntryKey);
			ProcessOutputSendMessage(OutEntry, OutputEntryKey, BusSend.SendLevel);
		}

		TArray<FSignalFlowEntryKey> StaleBusKeys;
		for (const auto& OutputPair : (*OutEntry)->Outputs)
		{
			if (OutputPair.Key.EntryType == ESignalFlowEntryType::Bus && !TouchedBusKeys.Contains(OutputPair.Key))
			{
				StaleBusKeys.Add(OutputPair.Key);
			}
		}

		for (const FSignalFlowEntryKey& StaleKey : StaleBusKeys)
		{
			RemoveOutputSendMessage(OutEntry, StaleKey);
		}
	}

	void FAtomSignalFlowTraceProvider::ProcessSubmixToSubmixSendMessage(const FSubmixToSubmixSendMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
	{
		const FSignalFlowEntryKey OutputEntryKey{ Msg.RuntimeID, ESignalFlowEntryType::Bus, Msg.ReceiverID };

		// A bus send with a level of 0 is considered inactive/disconnected, unlike sound-to-bus sends
		// where a momentary 0 level doesn't necessarily mean the connection itself is gone.
		if (Msg.SendLevel == 0.0f)
		{
			RemoveOutputSendMessage(OutEntry, OutputEntryKey);
			return;
		}

		ProcessOutputSendMessage(OutEntry, OutputEntryKey, Msg.SendLevel);

#if WITH_EDITORONLY_DATA
		if (OutEntry && OutEntry->IsValid())
		{
			if (FSignalFlowOutputData* SendData = (*OutEntry)->Outputs.Find(OutputEntryKey))
			{
				SendData->SendType = Msg.SendType;
			}
		}
#endif // WITH_EDITORONLY_DATA
	}

	void FAtomSignalFlowTraceProvider::TidyConnections(const TSet<FSignalFlowEntryKey>& RemovedKeys)
	{
		for (auto& [RuntimeID, Entries] : RuntimeDataMap)
		{
			for (auto& [EntryKey, Entry] : Entries)
			{
				if (!Entry.IsValid())
				{
					continue;
				}

				for (auto Itr = Entry->Inputs.CreateIterator(); Itr; ++Itr)
				{
					if (RemovedKeys.Contains(*Itr))
					{
						Itr.RemoveCurrent();
					}
				}

				for (auto Itr = Entry->Outputs.CreateIterator(); Itr; ++Itr)
				{
					if (RemovedKeys.Contains(Itr->Key))
					{
						Itr.RemoveCurrent();
					}
				}
			}
		}
	}

	void FAtomSignalFlowTraceProvider::OnTimingViewTimeMarkerChanged(double TimeMarker)
	{
		TSet<FSignalFlowEntryKey> ActiveEntries;
		TSet<FSignalFlowEntryKey> RemovedKeys;

		const FAtomInsightsCacheManager& CacheManager = FCriWareAtomInsightsModule::GetChecked().GetCacheManager();

		// IsAlive pings are sent every second, so nodes still alive at the marker are found by looking back
		// one second. Doubled to be sure none is missed.
		constexpr double MaxLookbackTime = 2.0;
		const double RangeCheckStart = FMath::Max(TimeMarker - MaxLookbackTime, 0.0);

		// Audio buses
		CacheManager.IterateOverRange<FAudioBusStartMessage>(AudioBusMessageNames::Start, RangeCheckStart, TimeMarker, [this, &ActiveEntries](const FAudioBusStartMessage& Msg)
		{
			TSharedPtr<FSignalFlowDashboardEntry>* Entry = CreateAudioBusEntry(Msg, &ActiveEntries);
			if (Entry && Entry->IsValid())
			{
				ProcessNewAudioBusEntry(Msg, Entry);
			}
		});

		CacheManager.IterateOverRange<FAudioBusStopMessage>(AudioBusMessageNames::Stop, RangeCheckStart, TimeMarker, [this, &ActiveEntries, &RemovedKeys](const FAudioBusStopMessage& Msg)
		{
			const FSignalFlowEntryKey EntryKey = { Msg.RuntimeID, ESignalFlowEntryType::AudioBus, Msg.AudioBusID };
			TSharedPtr<FSignalFlowDashboardEntry>* Entry = FindRuntimeEntry(Msg.RuntimeID, EntryKey);
			if (Entry && Entry->IsValid() && (*Entry)->Timestamp < Msg.Timestamp)
			{
				ActiveEntries.Remove(EntryKey);
				ProcessStopMessage(Msg.RuntimeID, Msg.Timestamp, Entry, RemovedKeys);
			}
		});

		// Buses
		CacheManager.IterateOverRange<FSubmixLoadedMessage>(SubmixMessageNames::Loaded, RangeCheckStart, TimeMarker, [this, &ActiveEntries](const FSubmixLoadedMessage& Msg)
		{
			TSharedPtr<FSignalFlowDashboardEntry>* Entry = CreateBusEntry(Msg, &ActiveEntries);
			if (Entry && Entry->IsValid())
			{
				ProcessNewBusEntry(Msg, Entry);
			}
		});

		CacheManager.IterateOverRange<FSubmixAlivePingMessage>(SubmixMessageNames::IsAlivePing, RangeCheckStart, TimeMarker, [this, &ActiveEntries](const FSubmixAlivePingMessage& Msg)
		{
			TSharedPtr<FSignalFlowDashboardEntry>* Entry = CreateBusEntry(Msg, &ActiveEntries);
			if (Entry && Entry->IsValid())
			{
				ProcessNewBusEntry(Msg, Entry);
			}
		});

		CacheManager.IterateOverRange<FSubmixUnloadedMessage>(SubmixMessageNames::Unloaded, RangeCheckStart, TimeMarker, [this, &ActiveEntries, &RemovedKeys](const FSubmixUnloadedMessage& Msg)
		{
			const FSignalFlowEntryKey EntryKey = { Msg.RuntimeID, ESignalFlowEntryType::Bus, Msg.SubmixID };
			TSharedPtr<FSignalFlowDashboardEntry>* Entry = FindRuntimeEntry(Msg.RuntimeID, EntryKey);
			if (Entry && Entry->IsValid() && (*Entry)->Timestamp < Msg.Timestamp)
			{
				ActiveEntries.Remove(EntryKey);
				ProcessStopMessage(Msg.RuntimeID, Msg.Timestamp, Entry, RemovedKeys);
			}
		});

		// Sound sources
		CacheManager.IterateOverRange<FSoundPlaybackStartMessage>(SoundMessageNames::SoundPlaybackStart, RangeCheckStart, TimeMarker, [this, &ActiveEntries](const FSoundPlaybackStartMessage& Msg)
		{
			TSharedPtr<FSignalFlowDashboardEntry>* Entry = CreateSoundSourceEntry(Msg, &ActiveEntries);
			if (Entry && Entry->IsValid())
			{
				ProcessNewSoundSourceEntry(Msg, Entry, &ActiveEntries);
			}
		});

		CacheManager.IterateOverRange<FSoundPlaybackIsAlivePingMessage>(SoundMessageNames::SoundPlaybackIsAlivePing, RangeCheckStart, TimeMarker, [this, &ActiveEntries](const FSoundPlaybackIsAlivePingMessage& Msg)
		{
			TSharedPtr<FSignalFlowDashboardEntry>* Entry = CreateSoundSourceEntry(Msg, &ActiveEntries);
			if (Entry && Entry->IsValid())
			{
				ProcessNewSoundSourceEntry(Msg, Entry, &ActiveEntries);
			}
		});

		CacheManager.IterateOverRange<FSoundPlaybackStopMessage>(SoundMessageNames::SoundPlaybackStop, RangeCheckStart, TimeMarker, [this, &ActiveEntries, &RemovedKeys](const FSoundPlaybackStopMessage& Msg)
		{
			const FSignalFlowEntryKey EntryKey = { Msg.RuntimeID, ESignalFlowEntryType::SoundSource, Msg.PlaybackInstancePlayOrder };
			TSharedPtr<FSignalFlowDashboardEntry>* Entry = FindRuntimeEntry(Msg.RuntimeID, EntryKey);
			if (Entry && Entry->IsValid() && (*Entry)->Timestamp < Msg.Timestamp)
			{
				if (TSharedPtr<FSignalFlowDashboardEntry>* OwnerObjectEntry = FindRuntimeEntry(Msg.RuntimeID, { Msg.RuntimeID, ESignalFlowEntryType::OwnerObject, Msg.ActiveSoundPlayOrder }))
				{
					if (OwnerObjectEntry->IsValid())
					{
						(*OwnerObjectEntry)->Outputs.Remove(EntryKey);
					}
				}

				ActiveEntries.Remove(EntryKey);
				ProcessStopMessage(Msg.RuntimeID, Msg.Timestamp, Entry, RemovedKeys);
			}
		});

		CacheManager.IterateOverRange<FSoundStopMessage>(SoundMessageNames::SoundStop, RangeCheckStart, TimeMarker, [this, &ActiveEntries, &RemovedKeys](const FSoundStopMessage& Msg)
		{
			const FSignalFlowEntryKey OwnerObjectEntryKey = { Msg.RuntimeID, ESignalFlowEntryType::OwnerObject, Msg.ActiveSoundPlayOrder };
			if (TSharedPtr<FSignalFlowDashboardEntry>* OwnerObjectEntry = FindRuntimeEntry(Msg.RuntimeID, OwnerObjectEntryKey))
			{
				if (OwnerObjectEntry->IsValid() && (*OwnerObjectEntry)->Timestamp < Msg.Timestamp)
				{
					RemovedKeys.Add(OwnerObjectEntryKey);
					ActiveEntries.Remove(OwnerObjectEntryKey);

					RemoveRuntimeEntry(Msg.RuntimeID, OwnerObjectEntryKey);
				}
			}
		});

		// Collect send levels, and drop everything that is not referenced at this point in time
		for (auto RuntimeItr = RuntimeDataMap.CreateIterator(); RuntimeItr; ++RuntimeItr)
		{
			for (auto EntryItr = RuntimeItr.Value().CreateIterator(); EntryItr; ++EntryItr)
			{
				if (ActiveEntries.Contains(EntryItr.Key()))
				{
					CollectSendInfoForTimestamp(EntryItr.Key(), &EntryItr.Value(), CacheManager, TimeMarker, RangeCheckStart);
				}
				else
				{
					RemovedKeys.Add(EntryItr.Key());
					EntryItr.RemoveCurrent();
					bForceGraphRefresh = true;
				}
			}

			// The runtime node alone carries no information, so remove it once nothing else is left
			const FSignalFlowEntryKey AtomRuntimeKey = { RuntimeItr.Key(), ESignalFlowEntryType::AtomRuntime, RuntimeItr.Key() };
			if (RuntimeItr.Value().Num() == 1 && RuntimeItr.Value().Contains(AtomRuntimeKey))
			{
				RemovedKeys.Add(AtomRuntimeKey);
				RuntimeItr.RemoveCurrent();
				bForceGraphRefresh = true;
			}
		}

		if (!RemovedKeys.IsEmpty())
		{
			TidyConnections(RemovedKeys);
			bForceGraphRefresh = true;
		}

		CollectParamsForTimestamp(CacheManager, ActiveEntries, TimeMarker);

		if (bForceGraphRefresh)
		{
			OnRequestGraphRefresh.Broadcast();
			bForceGraphRefresh = false;
		}

		// Call parent method to update LastMessageId
		FTraceProviderBase::OnTimingViewTimeMarkerChanged(TimeMarker);
	}

	void FAtomSignalFlowTraceProvider::CollectSendInfoForTimestamp(const FSignalFlowEntryKey& EntryKey, TSharedPtr<FSignalFlowDashboardEntry>* Entry, const FAtomInsightsCacheManager& CacheManager, const double TimeMarker, const double RangeCheckStart)
	{
		if (Entry == nullptr || !Entry->IsValid())
		{
			return;
		}

		switch (EntryKey.EntryType)
		{
			case ESignalFlowEntryType::SoundSource:
			{
				if (const FSoundToBusSendMessage* SoundToBusMsg = CacheManager.FindClosestMessage<FSoundToBusSendMessage>(SignalFlowMessageNames::SoundToBusSend, TimeMarker, GetTypeHash(EntryKey), RangeCheckStart))
				{
					ProcessSoundToBusSendMessage(*SoundToBusMsg, Entry);
				}

				if (const FSoundToAudioBusSendMessage* SoundToAudioBusMsg = CacheManager.FindClosestMessage<FSoundToAudioBusSendMessage>(SignalFlowMessageNames::SoundToAudioBusSend, TimeMarker, GetTypeHash(EntryKey), RangeCheckStart))
				{
					for (const FSignalFlowSendMessageBase::FSendInfoPair& AudioBusSend : SoundToAudioBusMsg->SendInfos)
					{
						const FSignalFlowEntryKey OutputEntryKey{ SoundToAudioBusMsg->RuntimeID, ESignalFlowEntryType::AudioBus, AudioBusSend.ReceiverID };
						ProcessOutputSendMessage(Entry, OutputEntryKey, AudioBusSend.SendLevel);
					}
				}
				break;
			}

			case ESignalFlowEntryType::Bus:
			{
				if (const FSubmixToSubmixSendMessage* SubmixToSubmixMsg = CacheManager.FindClosestMessage<FSubmixToSubmixSendMessage>(SignalFlowMessageNames::SubmixToSubmixSend, TimeMarker, GetTypeHash(EntryKey), RangeCheckStart))
				{
					ProcessSubmixToSubmixSendMessage(*SubmixToSubmixMsg, Entry);
				}
				break;
			}

			default:
			{
				break;
			}
		}
	}

	void FAtomSignalFlowTraceProvider::CollectParamsForTimestamp(const FAtomInsightsCacheManager& CacheManager, const TSet<FSignalFlowEntryKey>& ActiveEntries, const double TimeMarker)
	{
		TArray<FSignalFlowEntryKey> ActiveEntriesArray = ActiveEntries.Array();

		// Single-valued parameters, only carried by sound sources
		ParallelFor(ActiveEntriesArray.Num(), [&CacheManager, &ActiveEntriesArray, TimeMarker, this](const int32 Index)
		{
			const FSignalFlowEntryKey& EntryKey = ActiveEntriesArray[Index];
			if (EntryKey.EntryType != ESignalFlowEntryType::SoundSource)
			{
				return;
			}

			TSharedPtr<FSignalFlowDashboardEntry>* Entry = FindRuntimeEntry(EntryKey.RuntimeID, EntryKey);
			if (Entry == nullptr || !Entry->IsValid())
			{
				return;
			}

			auto MatchingParamPredicate = [&EntryKey](const FSoundParameterMessage& Msg)
			{
				return Msg.PlaybackInstancePlayOrder == EntryKey.EntryID;
			};

			if (const FSoundVolumeMessage* VolumeMessage = CacheManager.FindClosestMessageByPredicate<FSoundVolumeMessage>(SoundMessageNames::VolumeParam, TimeMarker, MatchingParamPredicate))
			{
				(*Entry)->Volume = VolumeMessage->Volume;
			}

			if (const FSoundPitchMessage* PitchMessage = CacheManager.FindClosestMessageByPredicate<FSoundPitchMessage>(SoundMessageNames::PitchParam, TimeMarker, MatchingParamPredicate))
			{
				(*Entry)->Pitch = PitchMessage->Pitch;
			}

			if (const FSoundLPFFreqMessage* LPFMessage = CacheManager.FindClosestMessageByPredicate<FSoundLPFFreqMessage>(SoundMessageNames::LPFFreqParam, TimeMarker, MatchingParamPredicate))
			{
				(*Entry)->LPFFreq = LPFMessage->LPFFrequency;
			}

			if (const FSoundHPFFreqMessage* HPFMessage = CacheManager.FindClosestMessageByPredicate<FSoundHPFFreqMessage>(SoundMessageNames::HPFFreqParam, TimeMarker, MatchingParamPredicate))
			{
				(*Entry)->HPFFreq = HPFMessage->HPFFrequency;
			}

			if (const FSoundPriorityMessage* PriorityMessage = CacheManager.FindClosestMessageByPredicate<FSoundPriorityMessage>(SoundMessageNames::PriorityParam, TimeMarker, MatchingParamPredicate))
			{
				(*Entry)->Priority = PriorityMessage->Priority;
			}

			if (const FSoundDistanceMessage* DistanceMessage = CacheManager.FindClosestMessageByPredicate<FSoundDistanceMessage>(SoundMessageNames::DistanceParam, TimeMarker, MatchingParamPredicate))
			{
				(*Entry)->Distance = DistanceMessage->Distance;
			}

			if (const FSoundDistanceAttenuationMessage* AttenuationMessage = CacheManager.FindClosestMessageByPredicate<FSoundDistanceAttenuationMessage>(SoundMessageNames::DistanceAttenuationParam, TimeMarker, MatchingParamPredicate))
			{
				(*Entry)->Attenuation = AttenuationMessage->DistanceAttenuation;
			}

			if (const FSoundRelativeRenderCostMessage* RelativeRenderCostMessage = CacheManager.FindClosestMessageByPredicate<FSoundRelativeRenderCostMessage>(SoundMessageNames::RelativeRenderCostParam, TimeMarker, MatchingParamPredicate))
			{
				(*Entry)->RelativeRenderCost = RelativeRenderCostMessage->RelativeRenderCost;
			}
		});

		// Amplitudes are gathered over a range rather than at a single point, so the wire animation
		// has a history to play back from
		constexpr double AmplitudeLookbackTime = 1.0;
		const double AmplitudeStartTime = FMath::Max(TimeMarker - AmplitudeLookbackTime, 0.0);

		CacheManager.IterateOverRange<FSoundEnvelopeMessage>(SoundMessageNames::EnvelopeParam, AmplitudeStartTime, TimeMarker, [this](const FSoundEnvelopeMessage& Msg)
		{
			const FSignalFlowEntryKey EntryKey{ Msg.RuntimeID, ESignalFlowEntryType::SoundSource, Msg.PlaybackInstancePlayOrder };
			if (TSharedPtr<FSignalFlowDashboardEntry>* Entry = FindRuntimeEntry(Msg.RuntimeID, EntryKey))
			{
				if (Entry->IsValid())
				{
					(*Entry)->Amplitude = Msg.Envelope;
					(*Entry)->WriteNewAmplitudeValue(Msg.Envelope);
				}
			}
		});
	}

	bool FAtomSignalFlowTraceProvider::ProcessMessages()
	{
		auto GetOwnerEntry = [this](const FSoundMessageBase& Msg, const uint32 ActiveSoundPlayOrder)
		{
			return FindRuntimeEntry(Msg.RuntimeID, { Msg.RuntimeID, ESignalFlowEntryType::OwnerObject, ActiveSoundPlayOrder });
		};

		auto GetSoundSourceEntry = [this](const FSoundMessageBase& Msg, const uint32 PlaybackInstancePlayOrder)
		{
			return FindRuntimeEntry(Msg.RuntimeID, { Msg.RuntimeID, ESignalFlowEntryType::SoundSource, PlaybackInstancePlayOrder });
		};

		auto GetEntryFromSendMessage = [this](const FSignalFlowSendMessageBase& Msg)
		{
			return FindRuntimeEntry(Msg.RuntimeID, { Msg.RuntimeID, ESignalFlowEntryType::SoundSource, Msg.SenderID });
		};

		auto GetAudioBusEntry = [this](const FAudioBusMessageBase& Msg)
		{
			return FindRuntimeEntry(Msg.RuntimeID, { Msg.RuntimeID, ESignalFlowEntryType::AudioBus, Msg.AudioBusID });
		};

		auto GetBusEntry = [this](const FSubmixMessageBase& Msg)
		{
			return FindRuntimeEntry(Msg.RuntimeID, { Msg.RuntimeID, ESignalFlowEntryType::Bus, Msg.SubmixID });
		};

		auto GetBusSendEntry = [this](const FSubmixToSubmixSendMessage& Msg)
		{
			return FindRuntimeEntry(Msg.RuntimeID, { Msg.RuntimeID, ESignalFlowEntryType::Bus, Msg.SenderID });
		};

		TSet<FSignalFlowEntryKey> RemovedKeys;

		ProcessMessageQueue<FAudioBusStartMessage>(TraceMessages.BusStartMessages,
			[this](const FAudioBusStartMessage& Msg) { return CreateAudioBusEntry(Msg); },
			[this](const FAudioBusStartMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry) { ProcessNewAudioBusEntry(Msg, OutEntry); });

		ProcessMessageQueue<FAudioBusStopMessage>(TraceMessages.BusStopMessages, GetAudioBusEntry,
			[this, &RemovedKeys](const FAudioBusStopMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry) { ProcessStopMessage(Msg.RuntimeID, Msg.Timestamp, OutEntry, RemovedKeys); });

		ProcessMessageQueue<FSubmixLoadedMessage>(TraceMessages.SubmixLoadedMessages,
			[this](const FSubmixLoadedMessage& Msg) { return CreateBusEntry(Msg); },
			[this](const FSubmixLoadedMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry) { ProcessNewBusEntry(Msg, OutEntry); });

		ProcessMessageQueue<FSubmixUnloadedMessage>(TraceMessages.SubmixUnloadedMessages, GetBusEntry,
			[this, &RemovedKeys](const FSubmixUnloadedMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry) { ProcessStopMessage(Msg.RuntimeID, Msg.Timestamp, OutEntry, RemovedKeys); });

		ProcessMessageQueue<FSoundPlaybackStartMessage>(TraceMessages.SoundPlaybackStartMessages,
			[this](const FSoundPlaybackStartMessage& Msg) { return CreateSoundSourceEntry(Msg); },
			[this](const FSoundPlaybackStartMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry) { ProcessNewSoundSourceEntry(Msg, OutEntry); });

		ProcessMessageQueue<FSoundToBusSendMessage>(TraceMessages.SoundToBusSendMessages, GetEntryFromSendMessage,
			[this](const FSoundToBusSendMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry) { ProcessSoundToBusSendMessage(Msg, OutEntry); });

		ProcessMessageQueue<FSoundToAudioBusSendMessage>(TraceMessages.SoundToAudioBusSendMessages, GetEntryFromSendMessage,
			[this](const FSoundToAudioBusSendMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
			{
				for (const FSignalFlowSendMessageBase::FSendInfoPair& AudioBusSend : Msg.SendInfos)
				{
					const FSignalFlowEntryKey OutputEntryKey{ Msg.RuntimeID, ESignalFlowEntryType::AudioBus, AudioBusSend.ReceiverID };
					ProcessOutputSendMessage(OutEntry, OutputEntryKey, AudioBusSend.SendLevel);
				}
			});

		ProcessMessageQueue<FSubmixToSubmixSendMessage>(TraceMessages.SubmixToSubmixSendMessages, GetBusSendEntry,
			[this](const FSubmixToSubmixSendMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry) { ProcessSubmixToSubmixSendMessage(Msg, OutEntry); });

		ProcessMessageQueue<FSoundPlaybackStopMessage>(TraceMessages.SoundPlaybackStopMessages,
			[this, &GetSoundSourceEntry](const FSoundPlaybackStopMessage& Msg) { return GetSoundSourceEntry(Msg, Msg.PlaybackInstancePlayOrder); },
			[this, &RemovedKeys, &GetOwnerEntry](const FSoundPlaybackStopMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
			{
				if (OutEntry && OutEntry->IsValid())
				{
					if (TSharedPtr<FSignalFlowDashboardEntry>* OwnerObjectEntry = GetOwnerEntry(Msg, Msg.ActiveSoundPlayOrder))
					{
						if (OwnerObjectEntry->IsValid())
						{
							(*OwnerObjectEntry)->Outputs.Remove((*OutEntry)->GetSignalFlowEntryKey());
						}
					}
				}

				ProcessStopMessage(Msg.RuntimeID, Msg.Timestamp, OutEntry, RemovedKeys);
			});

		ProcessMessageQueue<FSoundStopMessage>(TraceMessages.SoundStopMessages,
			[this, &GetOwnerEntry](const FSoundStopMessage& Msg) { return GetOwnerEntry(Msg, Msg.ActiveSoundPlayOrder); },
			[this, &RemovedKeys](const FSoundStopMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry) { ProcessStopMessage(Msg.RuntimeID, Msg.Timestamp, OutEntry, RemovedKeys); });

		if (!RemovedKeys.IsEmpty())
		{
			TidyConnections(RemovedKeys);
			bForceGraphRefresh = true;
		}

		ProcessMessageQueue<FSoundEnvelopeMessage>(TraceMessages.SoundEnvelopeMessages,
			[this, &GetSoundSourceEntry](const FSoundEnvelopeMessage& Msg) { return GetSoundSourceEntry(Msg, Msg.PlaybackInstancePlayOrder); },
			[this](const FSoundEnvelopeMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
			{
				if (OutEntry && OutEntry->IsValid())
				{
					(*OutEntry)->Amplitude = Msg.Envelope;
					(*OutEntry)->WriteNewAmplitudeValue(Msg.Envelope);
				}
			});

		ProcessMessageQueue<FSoundVolumeMessage>(TraceMessages.SoundVolumeMessages,
			[this, &GetSoundSourceEntry](const FSoundVolumeMessage& Msg) { return GetSoundSourceEntry(Msg, Msg.PlaybackInstancePlayOrder); },
			[this](const FSoundVolumeMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
			{
				if (OutEntry && OutEntry->IsValid())
				{
					(*OutEntry)->Volume = Msg.Volume;
				}
			});

		ProcessMessageQueue<FSoundPitchMessage>(TraceMessages.SoundPitchMessages,
			[this, &GetSoundSourceEntry](const FSoundPitchMessage& Msg) { return GetSoundSourceEntry(Msg, Msg.PlaybackInstancePlayOrder); },
			[this](const FSoundPitchMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
			{
				if (OutEntry && OutEntry->IsValid())
				{
					(*OutEntry)->Pitch = Msg.Pitch;
				}
			});

		ProcessMessageQueue<FSoundLPFFreqMessage>(TraceMessages.SoundLPFFreqMessages,
			[this, &GetSoundSourceEntry](const FSoundLPFFreqMessage& Msg) { return GetSoundSourceEntry(Msg, Msg.PlaybackInstancePlayOrder); },
			[this](const FSoundLPFFreqMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
			{
				if (OutEntry && OutEntry->IsValid())
				{
					(*OutEntry)->LPFFreq = Msg.LPFFrequency;
				}
			});

		ProcessMessageQueue<FSoundHPFFreqMessage>(TraceMessages.SoundHPFFreqMessages,
			[this, &GetSoundSourceEntry](const FSoundHPFFreqMessage& Msg) { return GetSoundSourceEntry(Msg, Msg.PlaybackInstancePlayOrder); },
			[this](const FSoundHPFFreqMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
			{
				if (OutEntry && OutEntry->IsValid())
				{
					(*OutEntry)->HPFFreq = Msg.HPFFrequency;
				}
			});

		ProcessMessageQueue<FSoundPriorityMessage>(TraceMessages.SoundPriorityMessages,
			[this, &GetSoundSourceEntry](const FSoundPriorityMessage& Msg) { return GetSoundSourceEntry(Msg, Msg.PlaybackInstancePlayOrder); },
			[this](const FSoundPriorityMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
			{
				if (OutEntry && OutEntry->IsValid())
				{
					(*OutEntry)->Priority = Msg.Priority;
				}
			});

		ProcessMessageQueue<FSoundDistanceMessage>(TraceMessages.SoundDistanceMessages,
			[this, &GetSoundSourceEntry](const FSoundDistanceMessage& Msg) { return GetSoundSourceEntry(Msg, Msg.PlaybackInstancePlayOrder); },
			[this](const FSoundDistanceMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
			{
				if (OutEntry && OutEntry->IsValid())
				{
					(*OutEntry)->Distance = Msg.Distance;
				}
			});

		ProcessMessageQueue<FSoundDistanceAttenuationMessage>(TraceMessages.SoundAttenuationMessages,
			[this, &GetSoundSourceEntry](const FSoundDistanceAttenuationMessage& Msg) { return GetSoundSourceEntry(Msg, Msg.PlaybackInstancePlayOrder); },
			[this](const FSoundDistanceAttenuationMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
			{
				if (OutEntry && OutEntry->IsValid())
				{
					(*OutEntry)->Attenuation = Msg.DistanceAttenuation;
				}
			});

		ProcessMessageQueue<FSoundRelativeRenderCostMessage>(TraceMessages.SoundRelativeRenderCostMessages,
			[this, &GetSoundSourceEntry](const FSoundRelativeRenderCostMessage& Msg) { return GetSoundSourceEntry(Msg, Msg.PlaybackInstancePlayOrder); },
			[this](const FSoundRelativeRenderCostMessage& Msg, TSharedPtr<FSignalFlowDashboardEntry>* OutEntry)
			{
				if (OutEntry && OutEntry->IsValid())
				{
					(*OutEntry)->RelativeRenderCost = Msg.RelativeRenderCost;
				}
			});

		if (bForceGraphRefresh)
		{
			OnRequestGraphRefresh.Broadcast();
			bForceGraphRefresh = false;
		}

		return true;
	}
} // namespace
