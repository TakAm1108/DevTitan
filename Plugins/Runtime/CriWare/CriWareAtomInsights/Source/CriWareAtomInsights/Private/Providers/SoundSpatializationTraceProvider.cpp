
#include "Providers/SoundSpatializationTraceProvider.h"

#include "Trace/Analyzer.h"
#include "TraceServices/Model/AnalysisSession.h"

#include "CriWareAtomInsightsModule.h"
#include "Cache/AtomInsightsCacheManager.h"

namespace Atom::Insights
{
	FName FSoundSpatializationTraceProvider::GetName_Static()
	{
		return "AtomSoundSpatializationProvider";
	}

	UE::Trace::IAnalyzer* FSoundSpatializationTraceProvider::ConstructAnalyzer(TraceServices::IAnalysisSession& InSession)
	{
		class FSoundSpatializationTraceAnalyzer : public FTraceAnalyzerBase
		{
		public:
			FSoundSpatializationTraceAnalyzer(TSharedRef<FSoundSpatializationTraceProvider> InProvider, TraceServices::IAnalysisSession& InSession)
				: FTraceAnalyzerBase(InProvider)
				, Session(InSession)
			{
			}

			virtual void OnAnalysisBegin(const FOnAnalysisContext& Context) override
			{
				FTraceAnalyzerBase::OnAnalysisBegin(Context);

				UE::Trace::IAnalyzer::FInterfaceBuilder& Builder = Context.InterfaceBuilder;
				Builder.RouteEvent(RouteId_Update,				"CriWareAtom", "SoundSpatialization");
				Builder.RouteEvent(RouteId_DistanceAttenuation,	"CriWareAtom", "SoundDistanceAttenuation");
				Builder.RouteEvent(RouteId_Volume,				"CriWareAtom", "SoundVolume");
				Builder.RouteEvent(RouteId_Envelope,				"CriWareAtom", "SoundSourceEnvelope");
				Builder.RouteEvent(RouteId_Stop,					"CriWareAtom", "SoundStop");
				Builder.RouteEvent(RouteId_Virtualize,				"CriWareAtom", "VirtualLoopVirtualize");
				Builder.RouteEvent(RouteId_Realize,				"CriWareAtom", "VirtualLoopStopOrRealize");
				Builder.RouteEvent(RouteId_Ping,					"CriWareAtom", "SoundIsAlivePing");
				Builder.RouteEvent(RouteId_ListenerTransform,		"CriWareAtom", "ListenerTransform");
			}

			virtual bool OnHandleEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context) override
			{
				LLM_SCOPE_BYNAME(TEXT("Insights/Atom::FSoundSpatializationTraceAnalyzer"));

				FSoundSpatializationMessages& Messages = GetProvider<FSoundSpatializationTraceProvider>().TraceMessages;

				switch (RouteId)
				{
				case RouteId_Update:
				{
					CacheMessage<FSoundSpatializationUpdateMessage>(Context, Messages.UpdateMessages);
					break;
				}

				case RouteId_DistanceAttenuation:
				{
					CacheMessage<FSoundSpatializationDistanceAttenuationMessage>(Context, Messages.DistanceAttenuationMessages);
					break;
				}

				case RouteId_Volume:
				{
					CacheMessage<FSoundSpatializationVolumeMessage>(Context, Messages.VolumeMessages);
					break;
				}

				case RouteId_Envelope:
				{
					CacheMessage<FSoundSpatializationEnvelopeMessage>(Context, Messages.EnvelopeMessages);
					break;
				}

				case RouteId_Stop:
				{
					CacheMessage<FSoundSpatializationStopMessage>(Context, Messages.StopMessages);
					break;
				}

				case RouteId_Virtualize:
				{
					CacheMessage<FSoundSpatializationVirtualizeMessage>(Context, Messages.VirtualizeMessages);
					break;
				}

				case RouteId_Realize:
				{
					CacheMessage<FSoundSpatializationRealizeMessage>(Context, Messages.RealizeMessages);
					break;
				}

				case RouteId_Ping:
				{
					CacheMessage<FSoundSpatializationPingMessage>(Context, Messages.PingMessages);
					break;
				}

				case RouteId_ListenerTransform:
				{
					CacheMessage<FSoundSpatializationListenerTransformMessage>(Context, Messages.ListenerTransformMessages);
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
				RouteId_Update,
				RouteId_DistanceAttenuation,
				RouteId_Volume,
				RouteId_Envelope,
				RouteId_Stop,
				RouteId_Virtualize,
				RouteId_Realize,
				RouteId_Ping,
				RouteId_ListenerTransform
			};

			TraceServices::IAnalysisSession& Session;
		};

		return new FSoundSpatializationTraceAnalyzer(AsShared(), InSession);
	}

	bool FSoundSpatializationTraceProvider::ProcessMessages()
	{
		auto GetOrCreateEntry = [this](const FSoundSpatializationMessageBase& Msg)
		{
			TSharedPtr<FSoundSpatializationDashboardEntry>* ToReturn = nullptr;

			UpdateRuntimeEntry(Msg.RuntimeID, Msg.PlayOrder, [&ToReturn, &Msg](TSharedPtr<FSoundSpatializationDashboardEntry>& Entry)
			{
				if (!Entry.IsValid())
				{
					Entry = MakeShared<FSoundSpatializationDashboardEntry>();
					Entry->RuntimeID = Msg.RuntimeID;
					Entry->PlayOrder = Msg.PlayOrder;
				}

				Entry->Timestamp = Msg.Timestamp;

				ToReturn = &Entry;
			});

			return ToReturn;
		};

		auto GetEntry = [this](const FSoundSpatializationMessageBase& Msg)
		{
			return FindRuntimeEntry(Msg.RuntimeID, Msg.PlayOrder);
		};

		ProcessMessageQueue<FSoundSpatializationUpdateMessage>(TraceMessages.UpdateMessages, GetOrCreateEntry,
			[this](const FSoundSpatializationUpdateMessage& Msg, TSharedPtr<FSoundSpatializationDashboardEntry>* OutEntry)
			{

				if (OutEntry)
				{
					FSoundSpatializationDashboardEntry& EntryRef = *OutEntry->Get();

					EntryRef.ActiveSoundPlayOrder = Msg.ActiveSoundPlayOrder;
					EntryRef.Location = FVector{ Msg.LocationX, Msg.LocationY, Msg.LocationZ };
					EntryRef.Rotator = FRotator{ Msg.RotatorPitch, Msg.RotatorYaw, Msg.RotatorRoll };
				}
			});

		ProcessMessageQueue<FSoundSpatializationDistanceAttenuationMessage>(TraceMessages.DistanceAttenuationMessages, GetEntry,
			[this](const FSoundSpatializationDistanceAttenuationMessage& Msg, TSharedPtr<FSoundSpatializationDashboardEntry>* OutEntry)
			{

				if (OutEntry)
				{
					(*OutEntry)->DistanceAttenuation = Msg.DistanceAttenuation;
				}
			});

		ProcessMessageQueue<FSoundSpatializationVolumeMessage>(TraceMessages.VolumeMessages, GetEntry,
			[this](const FSoundSpatializationVolumeMessage& Msg, TSharedPtr<FSoundSpatializationDashboardEntry>* OutEntry)
			{

				if (OutEntry)
				{
					(*OutEntry)->Volume = Msg.Volume;
				}
			});

		ProcessMessageQueue<FSoundSpatializationEnvelopeMessage>(TraceMessages.EnvelopeMessages, GetEntry,
			[this](const FSoundSpatializationEnvelopeMessage& Msg, TSharedPtr<FSoundSpatializationDashboardEntry>* OutEntry)
			{

				if (OutEntry)
				{
					(*OutEntry)->EnvelopeValue = Msg.Envelope;
				}
			});

		ProcessMessageQueue<FSoundSpatializationStopMessage>(TraceMessages.StopMessages,
			[](const FSoundSpatializationStopMessage&) -> TSharedPtr<FSoundSpatializationDashboardEntry>*
			{
				return nullptr;
			},
			[this](const FSoundSpatializationStopMessage& Msg, TSharedPtr<FSoundSpatializationDashboardEntry>*)
			{

				RemoveEntriesForStoppedSound(Msg.RuntimeID, Msg.ActiveSoundPlayOrder);
			});

		ProcessMessageQueue<FSoundSpatializationVirtualizeMessage>(TraceMessages.VirtualizeMessages,
			[](const FSoundSpatializationVirtualizeMessage&) -> TSharedPtr<FSoundSpatializationDashboardEntry>*
			{
				return nullptr;
			},
			[this](const FSoundSpatializationVirtualizeMessage& Msg, TSharedPtr<FSoundSpatializationDashboardEntry>*)
			{

				SetVirtualizedForActiveSound(Msg.RuntimeID, Msg.ActiveSoundPlayOrder, true);
			});

		ProcessMessageQueue<FSoundSpatializationRealizeMessage>(TraceMessages.RealizeMessages,
			[](const FSoundSpatializationRealizeMessage&) -> TSharedPtr<FSoundSpatializationDashboardEntry>*
			{
				return nullptr;
			},
			[this](const FSoundSpatializationRealizeMessage& Msg, TSharedPtr<FSoundSpatializationDashboardEntry>*)
			{

				SetVirtualizedForActiveSound(Msg.RuntimeID, Msg.ActiveSoundPlayOrder, false);
			});

		ProcessMessageQueue<FSoundSpatializationPingMessage>(TraceMessages.PingMessages,
			[](const FSoundSpatializationPingMessage&) -> TSharedPtr<FSoundSpatializationDashboardEntry>*
			{
				return nullptr;
			},
			[this](const FSoundSpatializationPingMessage& Msg, TSharedPtr<FSoundSpatializationDashboardEntry>*)
			{

				SetNameForActiveSound(Msg.RuntimeID, Msg.ActiveSoundPlayOrder, Msg.Name);
			});

		ProcessMessageQueue<FSoundSpatializationListenerTransformMessage>(TraceMessages.ListenerTransformMessages,
			[](const FSoundSpatializationListenerTransformMessage&) -> TSharedPtr<FSoundSpatializationDashboardEntry>*
			{
				return nullptr;
			},
			[this](const FSoundSpatializationListenerTransformMessage& Msg, TSharedPtr<FSoundSpatializationDashboardEntry>*)
			{
				const FVector Location{ Msg.LocationX, Msg.LocationY, Msg.LocationZ };
				const FRotator Rotator{ Msg.RotatorPitch, Msg.RotatorYaw, Msg.RotatorRoll };

				ListenerTransforms.FindOrAdd(Msg.RuntimeID).Add(Msg.ListenerIndex, FTransform(Rotator, Location));
			});

		return true;
	}

	void FSoundSpatializationTraceProvider::RemoveEntriesForStoppedSound(FAtomRuntimeId RuntimeID, uint32 ActiveSoundPlayOrder)
	{
		FRuntimeData* RuntimeData = RuntimeDataMap.Find(RuntimeID);
		if (!RuntimeData)
		{
			return;
		}

		TArray<uint32> PlayOrdersToRemove;
		for (const FEntryPair& Pair : *RuntimeData)
		{
			if (Pair.Value.IsValid() && Pair.Value->ActiveSoundPlayOrder == ActiveSoundPlayOrder)
			{
				PlayOrdersToRemove.Add(Pair.Key);
			}
		}

		for (uint32 PlayOrderToRemove : PlayOrdersToRemove)
		{
			RemoveRuntimeEntry(RuntimeID, PlayOrderToRemove);
		}
	}

	void FSoundSpatializationTraceProvider::SetVirtualizedForActiveSound(FAtomRuntimeId RuntimeID, uint32 ActiveSoundPlayOrder, bool bVirtualized)
	{
		FRuntimeData* RuntimeData = RuntimeDataMap.Find(RuntimeID);
		if (!RuntimeData)
		{
			return;
		}

		for (const FEntryPair& Pair : *RuntimeData)
		{
			if (Pair.Value.IsValid() && Pair.Value->ActiveSoundPlayOrder == ActiveSoundPlayOrder)
			{
				Pair.Value->bVirtualized = bVirtualized;
			}
		}
	}

	void FSoundSpatializationTraceProvider::SetNameForActiveSound(FAtomRuntimeId RuntimeID, uint32 ActiveSoundPlayOrder, FName InName)
	{
		FRuntimeData* RuntimeData = RuntimeDataMap.Find(RuntimeID);
		if (!RuntimeData)
		{
			return;
		}

		for (const FEntryPair& Pair : *RuntimeData)
		{
			if (Pair.Value.IsValid() && Pair.Value->ActiveSoundPlayOrder == ActiveSoundPlayOrder)
			{
				Pair.Value->Name = InName;
			}
		}
	}

	bool FSoundSpatializationTraceProvider::FindListenerTransform(FAtomRuntimeId RuntimeID, int32 ListenerIndex, FTransform& OutTransform) const
	{
		if (const TMap<int32, FTransform>* RuntimeListeners = ListenerTransforms.Find(RuntimeID))
		{
			if (const FTransform* Transform = RuntimeListeners->Find(ListenerIndex))
			{
				OutTransform = *Transform;
				return true;
			}
		}

		return false;
	}

	void FSoundSpatializationTraceProvider::OnTimingViewTimeMarkerChanged(double TimeMarker)
	{

		auto ProcessUpdateMessage = [this](const FSoundSpatializationUpdateMessage& Msg)
		{
			UpdateRuntimeEntry(Msg.RuntimeID, Msg.PlayOrder, [&Msg](TSharedPtr<FSoundSpatializationDashboardEntry>& Entry)
			{
				if (!Entry.IsValid())
				{
					Entry = MakeShared<FSoundSpatializationDashboardEntry>();
					Entry->RuntimeID = Msg.RuntimeID;
					Entry->PlayOrder = Msg.PlayOrder;
				}

				Entry->Timestamp = Msg.Timestamp;
				Entry->ActiveSoundPlayOrder = Msg.ActiveSoundPlayOrder;
				Entry->Location = FVector{ Msg.LocationX, Msg.LocationY, Msg.LocationZ };
				Entry->Rotator = FRotator{ Msg.RotatorPitch, Msg.RotatorYaw, Msg.RotatorRoll };
			});
		};

		// Replay every cached update up to TimeMarker, keeping only the latest per PlayOrder.
		RuntimeDataMap.Empty();

		const FAtomInsightsCacheManager& CacheManager = FCriWareAtomInsightsModule::GetChecked().GetCacheManager();

		CacheManager.IterateTo<FSoundSpatializationUpdateMessage>(SoundSpatializationMessageNames::Update, TimeMarker, [&ProcessUpdateMessage](const FSoundSpatializationUpdateMessage& UpdateCachedMessage)
		{
			ProcessUpdateMessage(UpdateCachedMessage);
		});

		// Remove entries for sounds that had already stopped by TimeMarker.
		auto ProcessStopMessage = [this](const FSoundSpatializationStopMessage& Msg)
		{
			RemoveEntriesForStoppedSound(Msg.RuntimeID, Msg.ActiveSoundPlayOrder);
		};

		CacheManager.IterateTo<FSoundSpatializationStopMessage>(SoundSpatializationMessageNames::Stop, TimeMarker, [&ProcessStopMessage](const FSoundSpatializationStopMessage& CachedMessage)
		{
			ProcessStopMessage(CachedMessage);
		});

		// Rebuild the latest bVirtualized state per ActiveSound. A sound alternates between virtualized and
		// realized as the listener moves in and out of range, so the two message types have to be compared by
		// timestamp: applying them in two separate passes would let the last type processed win over the last
		// event that actually happened.
		struct FVirtualizedState
		{
			double Timestamp = 0.0;
			bool bVirtualized = false;
		};

		TMap<TPair<FAtomRuntimeId, uint32>, FVirtualizedState> LatestVirtualizedStates;

		auto RecordVirtualizedState = [&LatestVirtualizedStates](const FAtomRuntimeId RuntimeID, const uint32 ActiveSoundPlayOrder, const double Timestamp, const bool bVirtualized)
		{
			FVirtualizedState& State = LatestVirtualizedStates.FindOrAdd({ RuntimeID, ActiveSoundPlayOrder });
			if (Timestamp >= State.Timestamp)
			{
				State.Timestamp = Timestamp;
				State.bVirtualized = bVirtualized;
			}
		};

		CacheManager.IterateTo<FSoundSpatializationVirtualizeMessage>(SoundSpatializationMessageNames::Virtualize, TimeMarker, [&RecordVirtualizedState](const FSoundSpatializationVirtualizeMessage& CachedMessage)
		{
			RecordVirtualizedState(CachedMessage.RuntimeID, CachedMessage.ActiveSoundPlayOrder, CachedMessage.Timestamp, true);
		});

		CacheManager.IterateTo<FSoundSpatializationRealizeMessage>(SoundSpatializationMessageNames::Realize, TimeMarker, [&RecordVirtualizedState](const FSoundSpatializationRealizeMessage& CachedMessage)
		{
			RecordVirtualizedState(CachedMessage.RuntimeID, CachedMessage.ActiveSoundPlayOrder, CachedMessage.Timestamp, false);
		});

		for (const auto& [ActiveSoundKey, State] : LatestVirtualizedStates)
		{
			SetVirtualizedForActiveSound(ActiveSoundKey.Key, ActiveSoundKey.Value, State.bVirtualized);
		}

		// Replay every Ping message up to TimeMarker to rebuild the latest name per ActiveSound.
		auto ProcessPingMessage = [this](const FSoundSpatializationPingMessage& Msg)
		{
			SetNameForActiveSound(Msg.RuntimeID, Msg.ActiveSoundPlayOrder, Msg.Name);
		};

		CacheManager.IterateTo<FSoundSpatializationPingMessage>(SoundSpatializationMessageNames::Ping, TimeMarker, [&ProcessPingMessage](const FSoundSpatializationPingMessage& CachedMessage)
		{
			ProcessPingMessage(CachedMessage);
		});

		auto ProcessDistanceAttenuationMessage = [this](const FSoundSpatializationDistanceAttenuationMessage& Msg)
		{
			if (TSharedPtr<FSoundSpatializationDashboardEntry>* Entry = FindRuntimeEntry(Msg.RuntimeID, Msg.PlayOrder))
			{
				(*Entry)->DistanceAttenuation = Msg.DistanceAttenuation;
			}
		};

		auto ProcessVolumeMessage = [this](const FSoundSpatializationVolumeMessage& Msg)
		{
			if (TSharedPtr<FSoundSpatializationDashboardEntry>* Entry = FindRuntimeEntry(Msg.RuntimeID, Msg.PlayOrder))
			{
				(*Entry)->Volume = Msg.Volume;
			}
		};

		auto ProcessEnvelopeMessage = [this](const FSoundSpatializationEnvelopeMessage& Msg)
		{
			if (TSharedPtr<FSoundSpatializationDashboardEntry>* Entry = FindRuntimeEntry(Msg.RuntimeID, Msg.PlayOrder))
			{
				(*Entry)->EnvelopeValue = Msg.Envelope;
			}
		};

		CacheManager.IterateTo<FSoundSpatializationDistanceAttenuationMessage>(SoundSpatializationMessageNames::DistanceAttenuation, TimeMarker, [&ProcessDistanceAttenuationMessage](const FSoundSpatializationDistanceAttenuationMessage& CachedMessage)
		{
			ProcessDistanceAttenuationMessage(CachedMessage);
		});

		CacheManager.IterateTo<FSoundSpatializationVolumeMessage>(SoundSpatializationMessageNames::Volume, TimeMarker, [&ProcessVolumeMessage](const FSoundSpatializationVolumeMessage& CachedMessage)
		{
			ProcessVolumeMessage(CachedMessage);
		});

		CacheManager.IterateTo<FSoundSpatializationEnvelopeMessage>(SoundSpatializationMessageNames::Envelope, TimeMarker, [&ProcessEnvelopeMessage](const FSoundSpatializationEnvelopeMessage& CachedMessage)
		{
			ProcessEnvelopeMessage(CachedMessage);
		});

		// Rebuild the latest listener transform per (RuntimeID, ListenerIndex) up to TimeMarker.
		ListenerTransforms.Empty();

		auto ProcessListenerTransformMessage = [this](const FSoundSpatializationListenerTransformMessage& Msg)
		{
			const FVector Location{ Msg.LocationX, Msg.LocationY, Msg.LocationZ };
			const FRotator Rotator{ Msg.RotatorPitch, Msg.RotatorYaw, Msg.RotatorRoll };

			ListenerTransforms.FindOrAdd(Msg.RuntimeID).Add(Msg.ListenerIndex, FTransform(Rotator, Location));
		};

		CacheManager.IterateTo<FSoundSpatializationListenerTransformMessage>(SoundSpatializationMessageNames::ListenerTransform, TimeMarker, [&ProcessListenerTransformMessage](const FSoundSpatializationListenerTransformMessage& CachedMessage)
		{
			ProcessListenerTransformMessage(CachedMessage);
		});

		// Call parent method to update LastMessageId
		FTraceProviderBase::OnTimingViewTimeMarkerChanged(TimeMarker);
	}
} // namespace
