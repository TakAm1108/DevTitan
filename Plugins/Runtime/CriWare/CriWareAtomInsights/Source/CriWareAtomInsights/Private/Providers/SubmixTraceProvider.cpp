
#include "Providers/SubmixTraceProvider.h"

#include "Async/ParallelFor.h"

#include "CriWareAtomInsightsModule.h"
#include "Cache/AtomInsightsCacheManager.h"

#if WITH_EDITOR
#include "Atom/AtomRuntime.h"
#include "Atom/AtomRuntimeManager.h"
#endif // WITH_EDITOR

namespace Atom::Insights
{
	namespace FSubmixTraceProviderPrivate
	{
#if WITH_EDITOR
		TSharedPtr<FSubmixDashboardEntry> CreateEntryFromAsset(const FString& InAssetPath)
		{
			TSharedPtr<FSubmixDashboardEntry> Entry = MakeShared<FSubmixDashboardEntry>();

			Entry->Timestamp = FPlatformTime::Seconds() - GStartTime;
			Entry->SubmixID = GetTypeHash(InAssetPath);

			Entry->Name = InAssetPath;

			if (const FAtomRuntimeManager* AtomRuntimeManager = FAtomRuntimeManager::Get())
			{
				const ICriWareAtomInsightsModule& AtomInsightsModule = ICriWareAtomInsightsModule::GetEditorChecked();
				const FAtomRuntimeId AtomRuntimeID = AtomInsightsModule.GetRuntimeID();

				if (const FAtomRuntime* AtomRuntime = static_cast<const FAtomRuntime*>(AtomRuntimeManager->GetAtomRuntimeRaw(AtomRuntimeID)))
				{
					Entry->AudioMeterInfo->NumChannels = AtomRuntime->GetRuntimeNumOutputChannels();
				}
			}

			return Entry;
		}
#endif // WITH_EDITOR
	}

	FSubmixTraceProvider::FSubmixTraceProvider()
		: TRuntimeDataMapTraceProvider<uint32, TSharedPtr<FSubmixDashboardEntry>>(GetName_Static())
	{
#if WITH_EDITOR
		RackAssetProvider.OnAssetAdded.BindRaw(this, &FSubmixTraceProvider::HandleOnSubmixAssetAdded);
		RackAssetProvider.OnAssetRemoved.BindRaw(this, &FSubmixTraceProvider::HandleOnSubmixAssetRemoved);
		RackAssetProvider.OnAssetListUpdated.BindRaw(this, &FSubmixTraceProvider::HandleOnSubmixAssetListUpdated);
		SoundfieldRackAssetProvider.OnAssetAdded.BindRaw(this, &FSubmixTraceProvider::HandleOnSubmixAssetAdded);
		SoundfieldRackAssetProvider.OnAssetRemoved.BindRaw(this, &FSubmixTraceProvider::HandleOnSubmixAssetRemoved);
		SoundfieldRackAssetProvider.OnAssetListUpdated.BindRaw(this, &FSubmixTraceProvider::HandleOnSubmixAssetListUpdated);
#endif // WITH_EDITOR
	}
	
	FSubmixTraceProvider::~FSubmixTraceProvider()
	{
#if WITH_EDITOR
		RackAssetProvider.OnAssetAdded.Unbind();
		RackAssetProvider.OnAssetRemoved.Unbind();
		RackAssetProvider.OnAssetListUpdated.Unbind();
		SoundfieldRackAssetProvider.OnAssetAdded.Unbind();
		SoundfieldRackAssetProvider.OnAssetRemoved.Unbind();
		SoundfieldRackAssetProvider.OnAssetListUpdated.Unbind();
#endif // WITH_EDITOR
	}

	FName FSubmixTraceProvider::GetName_Static()
	{
		static const FLazyName SubmixTraceProviderName = "AtomSubmixProvider";
		return SubmixTraceProviderName;
	}

	UE::Trace::IAnalyzer* FSubmixTraceProvider::ConstructAnalyzer(TraceServices::IAnalysisSession& InSession)
	{
		class FSubmixTraceAnalyzer : public FTraceAnalyzerBase
		{
		public:
			FSubmixTraceAnalyzer(TSharedRef<FSubmixTraceProvider> InProvider, TraceServices::IAnalysisSession& InSession)
				: FTraceAnalyzerBase(InProvider)
				, Session(InSession)
			{
			}

			virtual void OnAnalysisBegin(const FOnAnalysisContext& Context) override
			{
				FTraceAnalyzerBase::OnAnalysisBegin(Context);

				UE::Trace::IAnalyzer::FInterfaceBuilder& Builder = Context.InterfaceBuilder;

				Builder.RouteEvent(RouteId_Loaded,                  "CriWareAtom", "SubmixLoaded");
				Builder.RouteEvent(RouteId_AlivePing,               "CriWareAtom", "SubmixAlivePing");
				Builder.RouteEvent(RouteId_HasActivity,             "CriWareAtom", "SubmixHasActivity");
				Builder.RouteEvent(RouteId_LevelMeterEnabled,       "CriWareAtom", "SubmixLevelMeterEnabled");
				Builder.RouteEvent(RouteId_LevelMeterValues,        "CriWareAtom", "SubmixLevelMeterValues");
				Builder.RouteEvent(RouteId_LoudnessValues,          "CriWareAtom", "SubmixLoudnessValues");
				Builder.RouteEvent(RouteId_TruePeakValue,           "CriWareAtom", "SubmixTruePeakValue");
				Builder.RouteEvent(RouteId_Unloaded,                "CriWareAtom", "SubmixUnloaded");
			}

			virtual bool OnHandleEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context) override
			{
				LLM_SCOPE_BYNAME(TEXT("Insights/Atom::FSubmixTraceAnalyzer"));

				FSubmixMessages& Messages = GetProvider<FSubmixTraceProvider>().TraceMessages;

				switch (RouteId)
				{
					case RouteId_Loaded:
					{
						CacheMessage<FSubmixLoadedMessage>(Context, Messages.LoadedMessages);
						break;
					}

					case RouteId_AlivePing:
					{
						CacheMessage<FSubmixAlivePingMessage>(Context, Messages.AlivePingMessages);
						break;
					}

					case RouteId_HasActivity:
					{
						CacheMessage<FSubmixHasActivityMessage>(Context, Messages.HasActivityMessages);
						break;
					}

					case RouteId_LevelMeterEnabled:
					{
						CacheMessage<FSubmixLevelMeterEnabledMessage>(Context, Messages.LevelMeterEnabledMessages);
						break;
					}

					case RouteId_LevelMeterValues:
					{
						CacheMessage<FSubmixLevelMeterValuesMessage>(Context, Messages.LevelMeterValuesMessages);
						break;
					}

					case RouteId_LoudnessValues:
					{
						CacheMessage<FSubmixLoudnessValuesMessage>(Context, Messages.LoudnessValuesMessages);
						break;
					}

					case RouteId_TruePeakValue:
					{
						CacheMessage<FSubmixTruePeakValueMessage>(Context, Messages.TruePeakValueMessages);
						break;
					}

					case RouteId_Unloaded:
					{
						CacheMessage<FSubmixUnloadedMessage>(Context, Messages.UnloadedMessages);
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
				RouteId_Loaded,
				RouteId_AlivePing,
				RouteId_HasActivity,
				RouteId_LevelMeterEnabled,
				RouteId_LevelMeterValues,
				RouteId_LoudnessValues,
				RouteId_TruePeakValue,
				RouteId_Unloaded
			};

			TraceServices::IAnalysisSession& Session;
		};

		return new FSubmixTraceAnalyzer(AsShared(), InSession);
	}

	void FSubmixTraceProvider::OnTraceChannelsEnabled()
	{
		RuntimeDataMap.Empty();
		FTraceProviderBase::OnTraceChannelsEnabled();

#if WITH_EDITOR
		RackAssetProvider.RequestEntriesUpdate();
		SoundfieldRackAssetProvider.RequestEntriesUpdate();
		OnSubmixListUpdated.ExecuteIfBound();
#endif // WITH_EDITOR
	}

	bool FSubmixTraceProvider::ProcessMessages()
	{
		// Helper lambdas
		auto CreateEntry = [this](const FSubmixMessageBase& Msg)
		{
			TSharedPtr<FSubmixDashboardEntry>* ToReturn = nullptr;
			
			UpdateRuntimeEntry(Msg.RuntimeID, Msg.SubmixID, [&ToReturn, &Msg](TSharedPtr<FSubmixDashboardEntry>& Entry)
			{
				if (!Entry.IsValid())
				{
					Entry = MakeShared<FSubmixDashboardEntry>();
					Entry->SubmixID = Msg.SubmixID;
				}

				Entry->Timestamp = Msg.Timestamp;

				ToReturn = &Entry;
			});

			return ToReturn;
		};

		auto GetEntry = [this](const FSubmixMessageBase& Msg)
		{
			return FindRuntimeEntry(Msg.RuntimeID, Msg.SubmixID);
		};

		// Process messages
		ProcessMessageQueue<FSubmixLoadedMessage>(TraceMessages.LoadedMessages, CreateEntry,
		[this](const FSubmixLoadedMessage& Msg, TSharedPtr<FSubmixDashboardEntry>* OutEntry)
		{

			if (OutEntry)
			{
				FSubmixDashboardEntry& EntryRef = *OutEntry->Get();
				EntryRef.Name = Msg.Name;
				EntryRef.AudioMeterInfo->NumChannels = Msg.NumChannels;
				EntryRef.bIsMainSubmix = Msg.bIsMainSubmix;

				OnSubmixLoaded.ExecuteIfBound(Msg.SubmixID);
			}
		});

		ProcessMessageQueue<FSubmixAlivePingMessage>(TraceMessages.AlivePingMessages, CreateEntry,
		[this](const FSubmixAlivePingMessage& Msg, TSharedPtr<FSubmixDashboardEntry>* OutEntry)
		{

			if (OutEntry)
			{
				FSubmixDashboardEntry& EntryRef = *OutEntry->Get();
				EntryRef.Name = Msg.Name;
				EntryRef.AudioMeterInfo->NumChannels = Msg.NumChannels;
				EntryRef.bIsMainSubmix = Msg.bIsMainSubmix;
				EntryRef.bIsObjectBased = Msg.bIsObjectBased;
			}
		});

		ProcessMessageQueue<FSubmixHasActivityMessage>(TraceMessages.HasActivityMessages, GetEntry,
		[this](const FSubmixHasActivityMessage& Msg, TSharedPtr<FSubmixDashboardEntry>* OutEntry)
		{

			if (OutEntry)
			{
				FSubmixDashboardEntry& EntryRef = *OutEntry->Get();
				EntryRef.bHasActivity = Msg.bHasActivity;
				EntryRef.Timestamp = Msg.Timestamp;
			}
		});

		ProcessMessageQueue<FSubmixLevelMeterEnabledMessage>(TraceMessages.LevelMeterEnabledMessages, GetEntry,
		[this](const FSubmixLevelMeterEnabledMessage& Msg, TSharedPtr<FSubmixDashboardEntry>* OutEntry)
		{

			if (OutEntry)
			{
				FSubmixDashboardEntry& EntryRef = *OutEntry->Get();
				EntryRef.bLevelMeterEnabled = Msg.bLevelMeterEnabled;
				EntryRef.Timestamp = Msg.Timestamp;
			}
		});

		ProcessMessageQueue<FSubmixLevelMeterValuesMessage>(TraceMessages.LevelMeterValuesMessages, GetEntry,
		[this](const FSubmixLevelMeterValuesMessage& Msg, TSharedPtr<FSubmixDashboardEntry>* OutEntry)
		{

			if (OutEntry)
			{
				FSubmixDashboardEntry& EntryRef = *OutEntry->Get();

				EntryRef.AudioMeterInfo->EnvelopeValues = Msg.PeakValues;
				EntryRef.AudioMeterInfo->PeakHoldValues = Msg.PeakHoldValues;
				EntryRef.Timestamp = Msg.Timestamp;
			}
		});

		ProcessMessageQueue<FSubmixLoudnessValuesMessage>(TraceMessages.LoudnessValuesMessages, GetEntry,
		[this](const FSubmixLoudnessValuesMessage& Msg, TSharedPtr<FSubmixDashboardEntry>* OutEntry)
		{

			if (OutEntry)
			{
				FSubmixDashboardEntry& EntryRef = *OutEntry->Get();

				EntryRef.MomentaryLoudness = Msg.Momentary;
				EntryRef.ShortTermLoudness = Msg.ShortTerm;
				EntryRef.IntegratedLoudness = Msg.Integrated;
				EntryRef.Timestamp = Msg.Timestamp;
			}
		});

		ProcessMessageQueue<FSubmixTruePeakValueMessage>(TraceMessages.TruePeakValueMessages, GetEntry,
		[this](const FSubmixTruePeakValueMessage& Msg, TSharedPtr<FSubmixDashboardEntry>* OutEntry)
		{

			if (OutEntry)
			{
				FSubmixDashboardEntry& EntryRef = *OutEntry->Get();

				EntryRef.TruePeakMaxValueDb = Msg.TruePeakMaxValueDb;
				EntryRef.Timestamp = Msg.Timestamp;
			}
		});

		ProcessMessageQueue<FSubmixUnloadedMessage>(TraceMessages.UnloadedMessages, GetEntry,
		[this](const FSubmixUnloadedMessage& Msg, TSharedPtr<FSubmixDashboardEntry>* OutEntry)
		{

			if (OutEntry && (*OutEntry)->Timestamp < Msg.Timestamp)
			{
				// Turn off submix entry activity, do not remove it since we are in Editor mode.
				// We keep in the dashboard all registered submix assets from Content Browser
				FSubmixDashboardEntry& EntryRef = *OutEntry->Get();

				EntryRef.bHasActivity = false;

				TArray<float>& EnvelopeValues = EntryRef.AudioMeterInfo->EnvelopeValues;
				FMemory::Memzero(EnvelopeValues.GetData(), EnvelopeValues.Num() * sizeof(float));

				TArray<float>& PeakHoldValues = EntryRef.AudioMeterInfo->PeakHoldValues;
				FMemory::Memzero(PeakHoldValues.GetData(), PeakHoldValues.Num() * sizeof(float));
			}
		});

#if WITH_EDITOR
		if (bAssetsUpdated)
		{
			OnSubmixListUpdated.ExecuteIfBound();
			bAssetsUpdated = false;
		}
#endif // WITH_EDITOR

		return true;
	}

#if WITH_EDITOR
	void FSubmixTraceProvider::RequestEntriesUpdate()
	{
		RackAssetProvider.RequestEntriesUpdate();
		SoundfieldRackAssetProvider.RequestEntriesUpdate();
	}

	void FSubmixTraceProvider::HandleOnSubmixAssetAdded(const FString& InAssetPath)
	{
		using namespace FSubmixTraceProviderPrivate;

		if (const FAtomRuntimeManager* RuntimeManager = FAtomRuntimeManager::Get())
		{
			const FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");

			auto UpdateOrAddRuntimeEntry = [this](const FString& AssetPath, FAtomRuntimeId RuntimeID) -> int32
			{
				const uint32 SubmixID = GetTypeHash(AssetPath);
				const TSharedPtr<FSubmixDashboardEntry>* FoundSubmixDashboardEntry = FindRuntimeEntry(RuntimeID, SubmixID);

				if (FoundSubmixDashboardEntry == nullptr)
				{
					UpdateRuntimeEntry(RuntimeID, SubmixID, [&AssetPath](TSharedPtr<FSubmixDashboardEntry>& Entry)
					{
						if (!Entry.IsValid())
						{
							Entry = CreateEntryFromAsset(AssetPath);
						}
					});
				}

				return SubmixID;
			};

			const TArray<FAtomRuntime*> AtomRuntimes = RuntimeManager->GetAtomRuntimes();

			for (const FAtomRuntime* AtomRuntime : AtomRuntimes)
			{
				if (AtomRuntime == nullptr)
				{
					continue;
				}

				FAssetData AssetData = AssetRegistryModule.Get().GetAssetByObjectPath(FSoftObjectPath(InAssetPath));
				if (UAtomRack* Rack = Cast<UAtomRack>(AssetData.GetAsset()))
				{
					for (UAtomBus* Bus : Rack->Buses)
					{
						const int32 SubmixID = UpdateOrAddRuntimeEntry(Bus->GetPathName(), AtomRuntime->GetAtomRuntimeID());

						++LastUpdateID;
						OnSubmixAdded.ExecuteIfBound(SubmixID);
						bAssetsUpdated = true;
					}
				}
				else if (!AssetData.IsValid() || !Cast<UAtomSoundfieldRack>(AssetData.GetAsset()))
				{
					const int32 SubmixID = UpdateOrAddRuntimeEntry(InAssetPath, AtomRuntime->GetAtomRuntimeID());

					++LastUpdateID;
					OnSubmixAdded.ExecuteIfBound(SubmixID);
					bAssetsUpdated = true;
				}
			}
		}
	}

	void FSubmixTraceProvider::HandleOnSubmixAssetRemoved(const FString& InAssetPath)
	{
		if (const FAtomRuntimeManager* RuntimeManager = FAtomRuntimeManager::Get())
		{
			const FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");

			const TArray<FAtomRuntime*> AtomRuntimes = RuntimeManager->GetAtomRuntimes();

			for (const FAtomRuntime* AtomRuntime : AtomRuntimes)
			{
				if (AtomRuntime)
				{
					FAssetData AssetData = AssetRegistryModule.Get().GetAssetByObjectPath(FSoftObjectPath(InAssetPath));
					if (UAtomRack* Rack = Cast<UAtomRack>(AssetData.GetAsset()))
					{
						for (UAtomBus* Bus : Rack->Buses)
						{
							const uint32 SubmixID = GetTypeHash(InAssetPath);
							RemoveRuntimeEntry(AtomRuntime->GetAtomRuntimeID(), SubmixID);

							++LastUpdateID;
							OnSubmixRemoved.ExecuteIfBound(SubmixID);
							bAssetsUpdated = true;
						}
					}
					else if (!AssetData.IsValid() || !Cast<UAtomSoundfieldRack>(AssetData.GetAsset()))
					{
						const uint32 SubmixID = GetTypeHash(InAssetPath);
						RemoveRuntimeEntry(AtomRuntime->GetAtomRuntimeID(), SubmixID);

						++LastUpdateID;
						OnSubmixRemoved.ExecuteIfBound(SubmixID);
						bAssetsUpdated = true;
					}
				}
			}
		}
	}

	void FSubmixTraceProvider::HandleOnSubmixAssetListUpdated(const TArray<FString>& InAssetPaths)
	{
		using namespace FSubmixTraceProviderPrivate;

		const FAtomRuntimeManager* RuntimeManager = FAtomRuntimeManager::Get();

		if (RuntimeManager == nullptr)
		{
			return;
		}

		const FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");

		auto UpdateOrAddRuntimeEntry = [this](const FString& AssetPath, FAtomRuntimeId RuntimeID)
		{
			const uint32 SubmixID = GetTypeHash(AssetPath);
			const TSharedPtr<FSubmixDashboardEntry>* FoundSubmixDashboardEntry = FindRuntimeEntry(RuntimeID, SubmixID);

			if (FoundSubmixDashboardEntry == nullptr)
			{
				UpdateRuntimeEntry(RuntimeID, SubmixID, [&AssetPath](TSharedPtr<FSubmixDashboardEntry>& Entry)
				{
					if (!Entry.IsValid())
					{
						Entry = CreateEntryFromAsset(AssetPath);
					}
				});
			}
		};

		for (const FAtomRuntime* AtomRuntime : RuntimeManager->GetAtomRuntimes())
		{
			if (AtomRuntime == nullptr)
			{
				continue;
			}

			for (const FString& AssetPath : InAssetPaths)
			{
				FAssetData AssetData = AssetRegistryModule.Get().GetAssetByObjectPath(FSoftObjectPath(AssetPath));
				if (UAtomRack* Rack = Cast<UAtomRack>(AssetData.GetAsset()))
				{
					for (UAtomBus* Bus : Rack->Buses)
					{
						UpdateOrAddRuntimeEntry(Bus->GetPathName(), AtomRuntime->GetAtomRuntimeID());

						++LastUpdateID;
						OnSubmixListUpdated.ExecuteIfBound();
						bAssetsUpdated = true;
					}
				}
				else if (!AssetData.IsValid() || !Cast<UAtomSoundfieldRack>(AssetData.GetAsset()))
				{
					UpdateOrAddRuntimeEntry(AssetPath, AtomRuntime->GetAtomRuntimeID());

					++LastUpdateID;
					OnSubmixListUpdated.ExecuteIfBound();
					bAssetsUpdated = true;
				}
			}
		}
	}
#endif // WITH_EDITOR

	void FSubmixTraceProvider::OnTimingViewTimeMarkerChanged(double TimeMarker)
	{
		using namespace FSubmixTraceProviderPrivate;

		RuntimeDataMap.Empty();

		// Collect all the submix loaded messages registered until this point in time 
		auto ProcessSubmixLoadedMessage = [this](const FSubmixLoadedMessage& Msg)
		{
			UpdateRuntimeEntry(Msg.RuntimeID, Msg.SubmixID, [&Msg](TSharedPtr<FSubmixDashboardEntry>& Entry)
			{
				if (!Entry.IsValid())
				{
					Entry = MakeShared<FSubmixDashboardEntry>();
					Entry->SubmixID = Msg.SubmixID;
				}

				Entry->Timestamp = Msg.Timestamp;

				Entry->Name = *Msg.Name;
				Entry->AudioMeterInfo->NumChannels = Msg.NumChannels;
				Entry->bIsMainSubmix = Msg.bIsMainSubmix;
			});
		};

		const FAtomInsightsCacheManager& CacheManager = FCriWareAtomInsightsModule::GetChecked().GetCacheManager();
		CacheManager.IterateTo<FSubmixLoadedMessage>(SubmixMessageNames::Loaded, TimeMarker, [&ProcessSubmixLoadedMessage](const FSubmixLoadedMessage& SubmixLoadedCachedMessage)
		{
			ProcessSubmixLoadedMessage(SubmixLoadedCachedMessage);
		});

		// Collect all the submix alive ping messages registered until this point in time 
		auto ProcessSubmixAlivePingMessage = [this](const FSubmixAlivePingMessage& Msg)
		{
			UpdateRuntimeEntry(Msg.RuntimeID, Msg.SubmixID, [&Msg](TSharedPtr<FSubmixDashboardEntry>& Entry)
			{
				if (!Entry.IsValid())
				{
					Entry = MakeShared<FSubmixDashboardEntry>();
					Entry->SubmixID = Msg.SubmixID;
				}

				Entry->Timestamp = Msg.Timestamp;

				Entry->Name = *Msg.Name;
				Entry->AudioMeterInfo->NumChannels = Msg.NumChannels;
				Entry->bIsMainSubmix = Msg.bIsMainSubmix;
				Entry->bIsObjectBased = Msg.bIsObjectBased;
			});
		};

		CacheManager.IterateTo<FSubmixAlivePingMessage>(SubmixMessageNames::IsAlivePing, TimeMarker, [&ProcessSubmixAlivePingMessage](const FSubmixAlivePingMessage& SubmixAlivePingCachedMessage)
		{
			ProcessSubmixAlivePingMessage(SubmixAlivePingCachedMessage);
		});

		// Selectively remove loaded messages collected in the step above by knowing which submixes were unloaded.
		// With this we will know what are the available submixes at this point in time.
		auto ProcessSubmixUnloadedMessage = [this](const FSubmixUnloadedMessage& Msg)
		{
			auto* OutEntry = FindRuntimeEntry(Msg.RuntimeID, Msg.SubmixID);

			if (OutEntry && (*OutEntry)->Timestamp < Msg.Timestamp)
			{
				RemoveRuntimeEntry(Msg.RuntimeID, Msg.SubmixID);
			}
		};

		CacheManager.IterateTo<FSubmixUnloadedMessage>(SubmixMessageNames::Unloaded, TimeMarker, [&ProcessSubmixUnloadedMessage](const FSubmixUnloadedMessage& SubmixUnloadedCachedMessage)
		{
			ProcessSubmixUnloadedMessage(SubmixUnloadedCachedMessage);
		});

		const FRuntimeData* RuntimeData = FindFilteredRuntimeData();
		if (RuntimeData)
		{
			// Collect has activity messages from submixes (based on active submixes SubmixID)
			struct CachedEntryInfo
			{
				TOptional<FSubmixHasActivityMessage> HasActivityMessage;
				TOptional<FSubmixLevelMeterEnabledMessage> LevelMeterEnabledMessage;
				TOptional<FSubmixLevelMeterValuesMessage> LevelMeterValuesMessage;
				TOptional<FSubmixLoudnessValuesMessage> LoudnessValuesMessage;
				TOptional<FSubmixTruePeakValueMessage> TruePeakValueMessage;
			};

			TArray<uint32> SubmixIDArray;
			(*RuntimeData).GenerateKeyArray(SubmixIDArray);

			TArray<CachedEntryInfo> CachedEntryInfos;
			CachedEntryInfos.SetNum(SubmixIDArray.Num());

			ParallelFor(SubmixIDArray.Num(),
			[&SubmixIDArray, &CachedEntryInfos, &CacheManager, TimeMarker, this](const int32 Index)
			{
				const uint32 SubmixID = SubmixIDArray[Index];

				// HasActivity
				const FSubmixHasActivityMessage* FoundHasActivityCachedMessage = CacheManager.FindClosestMessage<FSubmixHasActivityMessage>(SubmixMessageNames::HasActivity, TimeMarker, SubmixID);
				if (FoundHasActivityCachedMessage)
				{
					CachedEntryInfos[Index].HasActivityMessage = *FoundHasActivityCachedMessage;
				}

				// LevelMeterEnabled
				const FSubmixLevelMeterEnabledMessage* FoundLevelMeterEnabledCachedMessage = CacheManager.FindClosestMessage<FSubmixLevelMeterEnabledMessage>(SubmixMessageNames::LevelMeterEnabled, TimeMarker, SubmixID);
				if (FoundLevelMeterEnabledCachedMessage)
				{
					CachedEntryInfos[Index].LevelMeterEnabledMessage = *FoundLevelMeterEnabledCachedMessage;
				}

				// LevelMeterValues
				const FSubmixLevelMeterValuesMessage* FoundLevelMeterValuesCachedMessage = CacheManager.FindClosestMessage<FSubmixLevelMeterValuesMessage>(SubmixMessageNames::LevelMeterValues, TimeMarker, SubmixID);
				if (FoundLevelMeterValuesCachedMessage)
				{
					CachedEntryInfos[Index].LevelMeterValuesMessage = *FoundLevelMeterValuesCachedMessage;
				}

				// LoudnessValues
				const FSubmixLoudnessValuesMessage* FoundLoudnessValuesCachedMessage = CacheManager.FindClosestMessage<FSubmixLoudnessValuesMessage>(SubmixMessageNames::LoudnessValues, TimeMarker, SubmixID);
				if (FoundLoudnessValuesCachedMessage)
				{
					CachedEntryInfos[Index].LoudnessValuesMessage = *FoundLoudnessValuesCachedMessage;
				}

				// TruePeakValue
				const FSubmixTruePeakValueMessage* FoundTruePeakValueCachedMessage = CacheManager.FindClosestMessage<FSubmixTruePeakValueMessage>(SubmixMessageNames::TruePeakValue, TimeMarker, SubmixID);
				if (FoundTruePeakValueCachedMessage)
				{
					CachedEntryInfos[Index].TruePeakValueMessage = *FoundTruePeakValueCachedMessage;
				}
			});

			// Update the device entries with the collected info
			for (const CachedEntryInfo& CachedEntryInfo : CachedEntryInfos)
			{
				if (CachedEntryInfo.HasActivityMessage.IsSet())
				{
					const FSubmixHasActivityMessage& HasActivityMessage = CachedEntryInfo.HasActivityMessage.GetValue();

					UpdateRuntimeEntry(HasActivityMessage.RuntimeID, HasActivityMessage.SubmixID, [&HasActivityMessage](TSharedPtr<FSubmixDashboardEntry>& Entry)
					{
						if (!Entry.IsValid())
						{
							Entry = MakeShared<FSubmixDashboardEntry>();
							Entry->SubmixID = HasActivityMessage.SubmixID;
						}

						Entry->Timestamp = HasActivityMessage.Timestamp;

						Entry->bHasActivity = HasActivityMessage.bHasActivity;
					});
				}

				if (CachedEntryInfo.LevelMeterEnabledMessage.IsSet())
				{
					const FSubmixLevelMeterEnabledMessage& LevelMeterEnabledMessage = CachedEntryInfo.LevelMeterEnabledMessage.GetValue();

					UpdateRuntimeEntry(LevelMeterEnabledMessage.RuntimeID, LevelMeterEnabledMessage.SubmixID, [&LevelMeterEnabledMessage](TSharedPtr<FSubmixDashboardEntry>& Entry)
					{
						if (!Entry.IsValid())
						{
							Entry = MakeShared<FSubmixDashboardEntry>();
							Entry->SubmixID = LevelMeterEnabledMessage.SubmixID;
						}

						Entry->Timestamp = LevelMeterEnabledMessage.Timestamp;

						Entry->bLevelMeterEnabled = LevelMeterEnabledMessage.bLevelMeterEnabled;
					});
				}

				if (CachedEntryInfo.LevelMeterValuesMessage.IsSet())
				{
					const FSubmixLevelMeterValuesMessage& LevelMeterValuesMessage = CachedEntryInfo.LevelMeterValuesMessage.GetValue();

					UpdateRuntimeEntry(LevelMeterValuesMessage.RuntimeID, LevelMeterValuesMessage.SubmixID, [&LevelMeterValuesMessage](TSharedPtr<FSubmixDashboardEntry>& Entry)
					{
						if (!Entry.IsValid())
						{
							Entry = MakeShared<FSubmixDashboardEntry>();
							Entry->SubmixID = LevelMeterValuesMessage.SubmixID;
						}

						Entry->Timestamp = LevelMeterValuesMessage.Timestamp;

						Entry->AudioMeterInfo->NumChannels = LevelMeterValuesMessage.PeakValues.Num();
						Entry->AudioMeterInfo->EnvelopeValues = LevelMeterValuesMessage.PeakValues;
						Entry->AudioMeterInfo->PeakHoldValues = LevelMeterValuesMessage.PeakHoldValues;
					});
				}

				if (CachedEntryInfo.LoudnessValuesMessage.IsSet())
				{
					const FSubmixLoudnessValuesMessage& LoudnessValuesMessage = CachedEntryInfo.LoudnessValuesMessage.GetValue();

					UpdateRuntimeEntry(LoudnessValuesMessage.RuntimeID, LoudnessValuesMessage.SubmixID, [&LoudnessValuesMessage](TSharedPtr<FSubmixDashboardEntry>& Entry)
					{
						if (!Entry.IsValid())
						{
							Entry = MakeShared<FSubmixDashboardEntry>();
							Entry->SubmixID = LoudnessValuesMessage.SubmixID;
						}

						Entry->Timestamp = LoudnessValuesMessage.Timestamp;

						Entry->MomentaryLoudness = LoudnessValuesMessage.Momentary;
						Entry->ShortTermLoudness = LoudnessValuesMessage.ShortTerm;
						Entry->IntegratedLoudness = LoudnessValuesMessage.Integrated;
					});
				}

				if (CachedEntryInfo.TruePeakValueMessage.IsSet())
				{
					const FSubmixTruePeakValueMessage& TruePeakValueMessage = CachedEntryInfo.TruePeakValueMessage.GetValue();

					UpdateRuntimeEntry(TruePeakValueMessage.RuntimeID, TruePeakValueMessage.SubmixID, [&TruePeakValueMessage](TSharedPtr<FSubmixDashboardEntry>& Entry)
					{
						if (!Entry.IsValid())
						{
							Entry = MakeShared<FSubmixDashboardEntry>();
							Entry->SubmixID = TruePeakValueMessage.SubmixID;
						}

						Entry->Timestamp = TruePeakValueMessage.Timestamp;

						Entry->TruePeakMaxValueDb = TruePeakValueMessage.TruePeakMaxValueDb;
					});
				}
			}
		}

		// Call parent method to update LastMessageId
		FTraceProviderBase::OnTimingViewTimeMarkerChanged(TimeMarker);

		OnTimeMarkerUpdated.ExecuteIfBound();
	}

#if WITH_EDITOR
	void FSubmixTraceProvider::OnTimeControlMethodReset()
	{
		RackAssetProvider.RequestEntriesUpdate();
		SoundfieldRackAssetProvider.RequestEntriesUpdate();
		OnSubmixListUpdated.ExecuteIfBound();
	}
#endif // WITH_EDITOR
} // namespace
