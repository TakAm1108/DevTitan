
#include "Providers/AudioBusTraceProvider.h"

#include "Async/ParallelFor.h"

#include "CriWareAtomInsightsModule.h"
#include "Cache/AtomInsightsCacheManager.h"

#if WITH_EDITOR
#include "Atom/AtomRuntime.h"
#include "Atom/AtomRuntimeManager.h"
#include "Atom/AtomAudioBus.h"
#endif // WITH_EDITOR

namespace Atom::Insights
{
	namespace FAudioBusTraceProviderPrivate
	{
#if WITH_EDITOR
		// Resolving an already-loaded object only finds buses referenced elsewhere; force-load
		// otherwise so freshly-discovered assets don't sit stuck at NumChannels == 0 forever.
		TObjectPtr<UAtomAudioBus> ResolveAudioBusFromPath(const FString& InAssetPath)
		{
			const FSoftObjectPath SoftPath(InAssetPath);

			TObjectPtr<UAtomAudioBus> AudioBus = Cast<UAtomAudioBus>(SoftPath.ResolveObject());
			if (AudioBus == nullptr && !IsGarbageCollecting())
			{
				AudioBus = Cast<UAtomAudioBus>(SoftPath.TryLoad());
			}

			return AudioBus;
		}

		TSharedPtr<FAudioBusDashboardEntry> CreateEntryFromAsset(const FString& InAssetPath, const TObjectPtr<UAtomAudioBus> InAudioBus)
		{
			TSharedPtr<FAudioBusDashboardEntry> Entry = MakeShared<FAudioBusDashboardEntry>();

			Entry->Timestamp = FPlatformTime::Seconds() - GStartTime;
			Entry->AudioBusID = InAudioBus ? InAudioBus->GetUniqueID() : INDEX_NONE;

			Entry->Name = InAssetPath;

			Entry->AudioMeterInfo->NumChannels = InAudioBus ? InAudioBus->GetNumChannels() : 0;
			Entry->AudioBusType = EAudioBusType::AssetBased;

			return Entry;
		}

		// Returns true when an existing entry's Name was upgraded to InAssetPath. False when an entry was newly created or already matched.
		bool ApplyAssetToEntry(TSharedPtr<FAudioBusDashboardEntry>& InOutEntry, const FString& InAssetPath, const TObjectPtr<UAtomAudioBus> InAudioBus)
		{
			if (!InOutEntry.IsValid())
			{
				InOutEntry = CreateEntryFromAsset(InAssetPath, InAudioBus);
				return false;
			}

			if (InOutEntry->Name == InAssetPath)
			{
				return false;
			}

			InOutEntry->Name = InAssetPath;
			InOutEntry->AudioBusType = EAudioBusType::AssetBased;

			if (InOutEntry->AudioMeterInfo->NumChannels == 0 && InAudioBus)
			{
				InOutEntry->AudioMeterInfo->NumChannels = InAudioBus->GetNumChannels();
			}

			return true;
		}
#endif // WITH_EDITOR
	}

	FAudioBusTraceProvider::FAudioBusTraceProvider()
		: TRuntimeDataMapTraceProvider<uint32, TSharedPtr<FAudioBusDashboardEntry>>(GetName_Static())
	{
#if WITH_EDITOR
		AudioBusAssetProvider.OnAssetAdded.BindRaw(this, &FAudioBusTraceProvider::HandleOnAudioBusAssetAdded);
		AudioBusAssetProvider.OnAssetRemoved.BindRaw(this, &FAudioBusTraceProvider::HandleOnAudioBusAssetRemoved);
		AudioBusAssetProvider.OnAssetListUpdated.BindRaw(this, &FAudioBusTraceProvider::HandleOnAudioBusAssetListUpdated);
#endif // WITH_EDITOR
	}

	FAudioBusTraceProvider::~FAudioBusTraceProvider()
	{
#if WITH_EDITOR
		AudioBusAssetProvider.OnAssetAdded.Unbind();
		AudioBusAssetProvider.OnAssetRemoved.Unbind();
		AudioBusAssetProvider.OnAssetListUpdated.Unbind();
#endif // WITH_EDITOR
	}

	FName FAudioBusTraceProvider::GetName_Static()
	{
		static const FLazyName AudioBusTraceProviderName = "AtomAudioBusProvider";
		return AudioBusTraceProviderName;
	}

	UE::Trace::IAnalyzer* FAudioBusTraceProvider::ConstructAnalyzer(TraceServices::IAnalysisSession& InSession)
	{
		class FAudioBusTraceAnalyzer : public FTraceAnalyzerBase
		{
		public:
			FAudioBusTraceAnalyzer(TSharedRef<FAudioBusTraceProvider> InProvider, TraceServices::IAnalysisSession& InSession)
				: FTraceAnalyzerBase(InProvider)
				, Session(InSession)
			{
			}

			virtual void OnAnalysisBegin(const FOnAnalysisContext& Context) override
			{
				FTraceAnalyzerBase::OnAnalysisBegin(Context);

				UE::Trace::IAnalyzer::FInterfaceBuilder& Builder = Context.InterfaceBuilder;

				Builder.RouteEvent(RouteId_Start,					"CriWareAtom", "AudioBusStart");
				Builder.RouteEvent(RouteId_HasActivity,				"CriWareAtom", "AudioBusHasActivity");
				Builder.RouteEvent(RouteId_EnvelopeFollowerEnabled,	"CriWareAtom", "AudioBusEnvelopeFollowerEnabled");
				Builder.RouteEvent(RouteId_EnvelopeValues,			"CriWareAtom", "AudioBusEnvelopeValues");
				Builder.RouteEvent(RouteId_Stop,					"CriWareAtom", "AudioBusStop");
			}

			virtual bool OnHandleEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context) override
			{
				LLM_SCOPE_BYNAME(TEXT("Insights/Atom::FAudioBusTraceAnalyzer"));

				FAudioBusMessages& Messages = GetProvider<FAudioBusTraceProvider>().TraceMessages;

				switch (RouteId)
				{
				case RouteId_Start:
				{
					CacheMessage<FAudioBusStartMessage>(Context, Messages.StartMessages);
					break;
				}

				case RouteId_HasActivity:
				{
					CacheMessage<FAudioBusHasActivityMessage>(Context, Messages.HasActivityMessages);
					break;
				}

				case RouteId_EnvelopeFollowerEnabled:
				{
					CacheMessage<FAudioBusEnvelopeFollowerEnabledMessage>(Context, Messages.EnvelopeFollowerEnabledMessages);
					break;
				}

				case RouteId_EnvelopeValues:
				{
					CacheMessage<FAudioBusEnvelopeValuesMessage>(Context, Messages.EnvelopeValuesMessages);
					break;
				}

				case RouteId_Stop:
				{
					CacheMessage<FAudioBusStopMessage>(Context, Messages.StopMessages);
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
				RouteId_Start,
				RouteId_HasActivity,
				RouteId_EnvelopeFollowerEnabled,
				RouteId_EnvelopeValues,
				RouteId_Stop
			};

			TraceServices::IAnalysisSession& Session;
		};

		return new FAudioBusTraceAnalyzer(AsShared(), InSession);
	}

	void FAudioBusTraceProvider::OnTraceChannelsEnabled()
	{
		FTraceProviderBase::OnTraceChannelsEnabled();

#if WITH_EDITOR
		AudioBusAssetProvider.RequestEntriesUpdate();
		OnAudioBusListUpdated.ExecuteIfBound();
#endif // WITH_EDITOR
	}

	bool FAudioBusTraceProvider::ProcessMessages()
	{
		// Helper lambdas
		auto CreateEntry = [this](const FAudioBusMessageBase& Msg)
			{
				TSharedPtr<FAudioBusDashboardEntry>* ToReturn = nullptr;

				UpdateRuntimeEntry(Msg.RuntimeID, Msg.AudioBusID, [&ToReturn, &Msg](TSharedPtr<FAudioBusDashboardEntry>& Entry)
				{
					if (!Entry.IsValid())
					{
						Entry = MakeShared<FAudioBusDashboardEntry>();
						Entry->AudioBusID = Msg.AudioBusID;
					}

					Entry->Timestamp = Msg.Timestamp;

					ToReturn = &Entry;
				});

				return ToReturn;
			};

		auto GetEntry = [this](const FAudioBusMessageBase& Msg)
			{
				return FindRuntimeEntry(Msg.RuntimeID, Msg.AudioBusID);
			};

		// Process messages
		ProcessMessageQueue<FAudioBusStartMessage>(TraceMessages.StartMessages, CreateEntry,
			[this](const FAudioBusStartMessage& Msg, TSharedPtr<FAudioBusDashboardEntry>* OutEntry)
			{

				if (OutEntry)
				{
					FAudioBusDashboardEntry& EntryRef = *OutEntry->Get();

					if (EntryRef.Name.IsEmpty())
					{
						EntryRef.Name = Msg.Name;
					}

					if (EntryRef.AudioMeterInfo->NumChannels == 0)
					{
						EntryRef.AudioMeterInfo->NumChannels = Msg.NumChannels;
					}

					if (EntryRef.AudioBusType == EAudioBusType::None)
					{
						EntryRef.AudioBusType = Msg.AudioBusType;
					}

					OnAudioBusStarted.ExecuteIfBound(Msg.AudioBusID);
				}
			});

		ProcessMessageQueue<FAudioBusHasActivityMessage>(TraceMessages.HasActivityMessages, GetEntry,
			[this](const FAudioBusHasActivityMessage& Msg, TSharedPtr<FAudioBusDashboardEntry>* OutEntry)
			{

				if (OutEntry)
				{
					FAudioBusDashboardEntry& EntryRef = *OutEntry->Get();
					EntryRef.bHasActivity = Msg.bHasActivity;
					EntryRef.Timestamp = Msg.Timestamp;
				}
			});

		ProcessMessageQueue<FAudioBusEnvelopeFollowerEnabledMessage>(TraceMessages.EnvelopeFollowerEnabledMessages, GetEntry,
			[this](const FAudioBusEnvelopeFollowerEnabledMessage& Msg, TSharedPtr<FAudioBusDashboardEntry>* OutEntry)
			{

				if (OutEntry)
				{
					FAudioBusDashboardEntry& EntryRef = *OutEntry->Get();
					EntryRef.bEnvelopeFollowerEnabled = Msg.bEnvelopeFollowerEnabled;
					EntryRef.Timestamp = Msg.Timestamp;
				}
			});

		ProcessMessageQueue<FAudioBusEnvelopeValuesMessage>(TraceMessages.EnvelopeValuesMessages, GetEntry,
			[this](const FAudioBusEnvelopeValuesMessage& Msg, TSharedPtr<FAudioBusDashboardEntry>* OutEntry)
			{

				if (OutEntry)
				{
					FAudioBusDashboardEntry& EntryRef = *OutEntry->Get();

					EntryRef.AudioMeterInfo->EnvelopeValues = Msg.EnvelopeValues;
					EntryRef.Timestamp = Msg.Timestamp;
				}
			});

		ProcessMessageQueue<FAudioBusStopMessage>(TraceMessages.StopMessages, GetEntry,
			[this](const FAudioBusStopMessage& Msg, TSharedPtr<FAudioBusDashboardEntry>* OutEntry)
			{

				if (OutEntry && (*OutEntry)->Timestamp < Msg.Timestamp)
				{
#if WITH_EDITOR
					// Turn off audio bus entry activity, do not remove it since we are in Editor mode.
					// We keep in the dashboard all registered audio bus assets from Content Browser
					FAudioBusDashboardEntry& EntryRef = *OutEntry->Get();

					EntryRef.bHasActivity = false;

					TArray<float>& EnvelopeValues = EntryRef.AudioMeterInfo->EnvelopeValues;
					FMemory::Memzero(EnvelopeValues.GetData(), EnvelopeValues.Num() * sizeof(float));

					if (EntryRef.AudioBusType == EAudioBusType::CodeGenerated)
#endif  // WITH_EDITOR
					{
						OnAudioBusRemoved.ExecuteIfBound(Msg.AudioBusID);
						RemoveRuntimeEntry(Msg.RuntimeID, Msg.AudioBusID);
					}
				}
			});

#if WITH_EDITOR
		if (bAssetsUpdated)
		{
			OnAudioBusListUpdated.ExecuteIfBound();
			bAssetsUpdated = false;
		}
#endif // WITH_EDITOR

		return true;
	}

#if WITH_EDITOR
	void FAudioBusTraceProvider::RequestEntriesUpdate()
	{
		AudioBusAssetProvider.RequestEntriesUpdate();
	}

	void FAudioBusTraceProvider::HandleOnAudioBusAssetAdded(const FString& InAssetPath)
	{
		using namespace FAudioBusTraceProviderPrivate;

		const TObjectPtr<UAtomAudioBus> AudioBus = ResolveAudioBusFromPath(InAssetPath);
		if (AudioBus == nullptr)
		{
			// Still not loaded (e.g. asset only referenced by path so far): skip rather than
			// register a placeholder under AudioBusID == INDEX_NONE, which would collide with
			// every other not-yet-loaded bus and hide them from the dashboard.
			return;
		}

		const uint32 AudioBusID = AudioBus->GetUniqueID();
		const bool bUpgraded = ApplyAssetEntryToAllRuntimes(InAssetPath, AudioBus, AudioBusID);

		++LastUpdateID;
		OnAudioBusAdded.ExecuteIfBound(AudioBusID);
		bAssetsUpdated = true;

		if (bUpgraded)
		{
			OnAudioBusNameResolved.Broadcast(AudioBusID);
		}
	}

	void FAudioBusTraceProvider::HandleOnAudioBusAssetRemoved(const FString& InAssetPath)
	{
		const FAtomRuntimeManager* RuntimeManager = FAtomRuntimeManager::Get();
		if (RuntimeManager == nullptr)
		{
			return;
		}

		// The UAtomAudioBus is already gone by this point, so match the entry by its Name.
		for (const FAtomRuntime* AtomRuntime : RuntimeManager->GetAtomRuntimes())
		{
			if (AtomRuntime == nullptr)
			{
				continue;
			}

			const FRuntimeData* RuntimeData = RuntimeDataMap.Find(AtomRuntime->GetAtomRuntimeID());
			if (RuntimeData == nullptr)
			{
				continue;
			}

			uint32 AudioBusIDToRemove = INDEX_NONE;
			for (const FEntryPair& Pair : *RuntimeData)
			{
				if (Pair.Value.IsValid() && Pair.Value->Name == InAssetPath)
				{
					AudioBusIDToRemove = Pair.Key;
					break;
				}
			}

			if (AudioBusIDToRemove != static_cast<uint32>(INDEX_NONE))
			{
				RemoveRuntimeEntry(AtomRuntime->GetAtomRuntimeID(), AudioBusIDToRemove);

				++LastUpdateID;
				OnAudioBusRemoved.ExecuteIfBound(AudioBusIDToRemove);
				bAssetsUpdated = true;
			}
		}
	}

	void FAudioBusTraceProvider::HandleOnAudioBusAssetListUpdated(const TArray<FString>& InAssetPaths)
	{
		using namespace FAudioBusTraceProviderPrivate;

		const FAtomRuntimeManager* RuntimeManager = FAtomRuntimeManager::Get();

		if (RuntimeManager == nullptr)
		{
			return;
		}

		for (const FString& AssetPath : InAssetPaths)
		{
			const TObjectPtr<UAtomAudioBus> AudioBus = ResolveAudioBusFromPath(AssetPath);
			if (AudioBus == nullptr)
			{
				// Still not loaded: skip rather than register a placeholder under
				// AudioBusID == INDEX_NONE, which would collide with every other
				// not-yet-loaded bus and hide them from the dashboard.
				continue;
			}

			const uint32 AudioBusID = AudioBus->GetUniqueID();
			const bool bUpgraded = ApplyAssetEntryToAllRuntimes(AssetPath, AudioBus, AudioBusID);
			if (bUpgraded)
			{
				OnAudioBusNameResolved.Broadcast(AudioBusID);
			}
		}

		++LastUpdateID;
		OnAudioBusListUpdated.ExecuteIfBound();
		bAssetsUpdated = true;
	}

	bool FAudioBusTraceProvider::ApplyAssetEntryToAllRuntimes(const FString& InAssetPath, const TObjectPtr<UAtomAudioBus> InAudioBus, const uint32 InAudioBusID)
	{
		using namespace FAudioBusTraceProviderPrivate;

		const FAtomRuntimeManager* RuntimeManager = FAtomRuntimeManager::Get();
		if (RuntimeManager == nullptr)
		{
			return false;
		}

		bool bAnyEntryUpgraded = false;

		for (const FAtomRuntime* AtomRuntime : RuntimeManager->GetAtomRuntimes())
		{
			if (AtomRuntime == nullptr)
			{
				continue;
			}

			UpdateRuntimeEntry(AtomRuntime->GetAtomRuntimeID(), InAudioBusID, [&InAssetPath, &InAudioBus, &bAnyEntryUpgraded](TSharedPtr<FAudioBusDashboardEntry>& Entry)
			{
				if (ApplyAssetToEntry(Entry, InAssetPath, InAudioBus))
				{
					bAnyEntryUpgraded = true;
				}
			});
		}

		return bAnyEntryUpgraded;
	}

	FString FAudioBusTraceProvider::GetResolvedBusName(const FAtomRuntimeId InRuntimeID, const uint32 InAudioBusID, const FString& InFallbackName) const
	{
		const TSharedPtr<FAudioBusDashboardEntry>* const FoundEntry = FindRuntimeEntry(InRuntimeID, InAudioBusID);
		if (FoundEntry && FoundEntry->IsValid() && !(*FoundEntry)->Name.IsEmpty())
		{
			return (*FoundEntry)->Name;
		}

		return InFallbackName;
	}
#endif // WITH_EDITOR

	void FAudioBusTraceProvider::OnTimingViewTimeMarkerChanged(double TimeMarker)
	{
		using namespace FAudioBusTraceProviderPrivate;

		RuntimeDataMap.Empty();

		// Collect all the audio bus start messages registered until this point in time 
		auto ProcessBusStartMessage = [this](const FAudioBusStartMessage& Msg)
			{
				UpdateRuntimeEntry(Msg.RuntimeID, Msg.AudioBusID, [&Msg](TSharedPtr<FAudioBusDashboardEntry>& Entry)
					{
						if (!Entry.IsValid())
						{
							Entry = MakeShared<FAudioBusDashboardEntry>();
							Entry->AudioBusID = Msg.AudioBusID;
						}

						Entry->Timestamp = Msg.Timestamp;

						Entry->Name = *Msg.Name;
						Entry->AudioMeterInfo->NumChannels = Msg.NumChannels;
						Entry->AudioBusType = Msg.AudioBusType;
					});
			};

		const FAtomInsightsCacheManager& CacheManager = FCriWareAtomInsightsModule::GetChecked().GetCacheManager();
		CacheManager.IterateTo<FAudioBusStartMessage>(AudioBusMessageNames::Start, TimeMarker, [&ProcessBusStartMessage](const FAudioBusStartMessage& AudioBusStartCachedMessage)
			{
				ProcessBusStartMessage(AudioBusStartCachedMessage);
			});

		// Selectively remove start messages collected in the step above by knowing which audio buses were stopped.
		// With this we will know what are the available audio buses at this point in time.
		auto ProcessBusStopMessage = [this](const FAudioBusStopMessage& Msg)
			{
				auto* OutEntry = FindRuntimeEntry(Msg.RuntimeID, Msg.AudioBusID);

				if (OutEntry && (*OutEntry)->Timestamp < Msg.Timestamp)
				{
					RemoveRuntimeEntry(Msg.RuntimeID, Msg.AudioBusID);
				}
			};

		CacheManager.IterateTo<FAudioBusStopMessage>(AudioBusMessageNames::Stop, TimeMarker, [&ProcessBusStopMessage](const FAudioBusStopMessage& AudioBusStopCachedMessage)
			{
				ProcessBusStopMessage(AudioBusStopCachedMessage);
			});

		const FRuntimeData* RuntimeData = FindFilteredRuntimeData();
		if (RuntimeData)
		{
			// Collect has activity messages from audio buses (based on active audio buses AudioBusID)
			struct CachedEntryInfo
			{
				TOptional<FAudioBusHasActivityMessage> HasActivityMessage;
				TOptional<FAudioBusEnvelopeFollowerEnabledMessage> EnvelopeFollowerEnabledMessage;
				TOptional<FAudioBusEnvelopeValuesMessage> EnvelopeValuesMessage;
			};

			TArray<uint32> AudioBusIDArray;
			(*RuntimeData).GenerateKeyArray(AudioBusIDArray);

			TArray<CachedEntryInfo> CachedEntryInfos;
			CachedEntryInfos.SetNum(AudioBusIDArray.Num());

			ParallelFor(AudioBusIDArray.Num(),
				[&AudioBusIDArray, &CachedEntryInfos, &CacheManager, TimeMarker, this](const int32 Index)
			{
				const uint32 AudioBusID = AudioBusIDArray[Index];

				// HasActivity
				const FAudioBusHasActivityMessage* FoundHasActivityCachedMessage = CacheManager.FindClosestMessage<FAudioBusHasActivityMessage>(AudioBusMessageNames::HasActivity, TimeMarker, AudioBusID);
				if (FoundHasActivityCachedMessage)
				{
					CachedEntryInfos[Index].HasActivityMessage = *FoundHasActivityCachedMessage;
				}

				// EnvelopeFollowerEnabled
				const FAudioBusEnvelopeFollowerEnabledMessage* FoundEnvelopeFollowerEnabledCachedMessage = CacheManager.FindClosestMessage<FAudioBusEnvelopeFollowerEnabledMessage>(AudioBusMessageNames::EnvelopeFollowerEnabled, TimeMarker, AudioBusID);
				if (FoundEnvelopeFollowerEnabledCachedMessage)
				{
					CachedEntryInfos[Index].EnvelopeFollowerEnabledMessage = *FoundEnvelopeFollowerEnabledCachedMessage;
				}

				// Envelope Values
				const FAudioBusEnvelopeValuesMessage* FoundEnvelopeValuesCachedMessage = CacheManager.FindClosestMessage<FAudioBusEnvelopeValuesMessage>(AudioBusMessageNames::EnvelopeValues, TimeMarker, AudioBusID);
				if (FoundEnvelopeValuesCachedMessage)
				{
					CachedEntryInfos[Index].EnvelopeValuesMessage = *FoundEnvelopeValuesCachedMessage;
				}
			});

			// Update the device entries with the collected info
			for (const CachedEntryInfo& CachedEntryInfo : CachedEntryInfos)
			{
				if (CachedEntryInfo.HasActivityMessage.IsSet())
				{
					const FAudioBusHasActivityMessage& HasActivityMessage = CachedEntryInfo.HasActivityMessage.GetValue();

					UpdateRuntimeEntry(HasActivityMessage.RuntimeID, HasActivityMessage.AudioBusID, [&HasActivityMessage](TSharedPtr<FAudioBusDashboardEntry>& Entry)
						{
							if (!Entry.IsValid())
							{
								Entry = MakeShared<FAudioBusDashboardEntry>();
								Entry->AudioBusID = HasActivityMessage.AudioBusID;
							}

							Entry->Timestamp = HasActivityMessage.Timestamp;

							Entry->bHasActivity = HasActivityMessage.bHasActivity;
						});
				}

				if (CachedEntryInfo.EnvelopeFollowerEnabledMessage.IsSet())
				{
					const FAudioBusEnvelopeFollowerEnabledMessage& EnvelopeFollowerEnabledMessage = CachedEntryInfo.EnvelopeFollowerEnabledMessage.GetValue();

					UpdateRuntimeEntry(EnvelopeFollowerEnabledMessage.RuntimeID, EnvelopeFollowerEnabledMessage.AudioBusID, [&EnvelopeFollowerEnabledMessage](TSharedPtr<FAudioBusDashboardEntry>& Entry)
						{
							if (!Entry.IsValid())
							{
								Entry = MakeShared<FAudioBusDashboardEntry>();
								Entry->AudioBusID = EnvelopeFollowerEnabledMessage.AudioBusID;
							}

							Entry->Timestamp = EnvelopeFollowerEnabledMessage.Timestamp;

							Entry->bEnvelopeFollowerEnabled = EnvelopeFollowerEnabledMessage.bEnvelopeFollowerEnabled;
						});
				}

				if (CachedEntryInfo.EnvelopeValuesMessage.IsSet())
				{
					const FAudioBusEnvelopeValuesMessage& EnvelopeValuesMessage = CachedEntryInfo.EnvelopeValuesMessage.GetValue();

					UpdateRuntimeEntry(EnvelopeValuesMessage.RuntimeID, EnvelopeValuesMessage.AudioBusID, [&EnvelopeValuesMessage](TSharedPtr<FAudioBusDashboardEntry>& Entry)
						{
							if (!Entry.IsValid())
							{
								Entry = MakeShared<FAudioBusDashboardEntry>();
								Entry->AudioBusID = EnvelopeValuesMessage.AudioBusID;
							}

							Entry->Timestamp = EnvelopeValuesMessage.Timestamp;

							Entry->AudioMeterInfo->NumChannels = EnvelopeValuesMessage.EnvelopeValues.Num();
							Entry->AudioMeterInfo->EnvelopeValues = EnvelopeValuesMessage.EnvelopeValues;
						});
				}
			}
		}

		// Call parent method to update LastMessageId
		FTraceProviderBase::OnTimingViewTimeMarkerChanged(TimeMarker);

		OnTimeMarkerUpdated.ExecuteIfBound();
	}

#if WITH_EDITOR
	void FAudioBusTraceProvider::OnTimeControlMethodReset()
	{
		AudioBusAssetProvider.RequestEntriesUpdate();
		OnAudioBusListUpdated.ExecuteIfBound();
	}
#endif // WITH_EDITOR
} // namespace
