
#include "Providers/AtomEventLogTraceProvider.h"

#include "AtomInsightsTimingViewExtender.h"
#include "Trace/Analyzer.h"
#include "TraceServices/Model/AnalysisSession.h"
#include "TraceServices/ModuleService.h"

#if WITH_EDITOR
#include "CriWareAtomInsightsLog.h"
#endif // WITH_EDITOR

#define LOCTEXT_NAMESPACE "AtomInsights"

namespace Atom::Insights
{
	FAtomEventLogTraceProvider::FAtomEventLogTraceProvider()
		: TRuntimeDataMapTraceProvider<uint32, TSharedPtr<FAtomEventLogDashboardEntry>>(GetName_Static())
	{
		FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();
		CacheManager.OnChunkOverwritten.AddRaw(this, &FAtomEventLogTraceProvider::OnCacheChunkOverwritten);
	}

	FAtomEventLogTraceProvider::~FAtomEventLogTraceProvider()
	{
		if (FModuleManager::Get().IsModuleLoaded("CriWareAtomInsights"))
		{
			FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();
			CacheManager.OnChunkOverwritten.RemoveAll(this);
		}
	}

	UE::Trace::IAnalyzer* FAtomEventLogTraceProvider::ConstructAnalyzer(TraceServices::IAnalysisSession& InSession)
	{
		class FAtomEventLogTraceAnalyzer : public FTraceAnalyzerBase
		{
		public:
			FAtomEventLogTraceAnalyzer(TSharedRef<FAtomEventLogTraceProvider> InProvider, TraceServices::IAnalysisSession& InSession)
				: FTraceAnalyzerBase(InProvider)
				, Session(InSession)
			{
			}

			virtual void OnAnalysisBegin(const FOnAnalysisContext& Context) override
			{
				FTraceAnalyzerBase::OnAnalysisBegin(Context);

				UE::Trace::IAnalyzer::FInterfaceBuilder& Builder = Context.InterfaceBuilder;
				Builder.RouteEvent(RouteId_EventLog, "CriWareAtom", "EventLog");
				Builder.RouteEvent(RouteId_SoundStart, "CriWareAtom", "SoundStart");
				Builder.RouteEvent(RouteId_SoundStop, "CriWareAtom", "SoundStop");
			}

			virtual bool OnHandleEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context) override
			{
				LLM_SCOPE_BYNAME(TEXT("Insights/Atom::FAtomEventLogTraceAnalyzer"));

				FAtomEventLogMessages& Messages = GetProvider<FAtomEventLogTraceProvider>().TraceMessages;
				switch (RouteId)
				{
					case RouteId_EventLog:
					case RouteId_SoundStart:
					case RouteId_SoundStop:
					{
						CacheMessage<FAtomEventLogMessage>(Context, Messages.AtomEventLogMessages);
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

		protected:
			virtual bool ShouldProcessNewEvents() const override
			{
				return GetProvider<FAtomEventLogTraceProvider>().GetMessageCacheAndProcessingStatus() != ECacheAndProcess::None;
			}

		private:
			enum : uint16
			{
				RouteId_EventLog,
				RouteId_SoundStart,
				RouteId_SoundStop
			};

			TraceServices::IAnalysisSession& Session;
		};

		PlayOrderToActorInfoMap.Empty();

		CacheStartTimestamp = 0.0;
		bCacheChunksUpdated = false;

		return new FAtomEventLogTraceAnalyzer(AsShared(), InSession);
	}

	FName FAtomEventLogTraceProvider::GetName_Static()
	{
		return "AtomEventLogProvider";
	}

	bool FAtomEventLogTraceProvider::IsMessageProcessingPaused() const
	{
		return GetMessageCacheAndProcessingStatus() == ECacheAndProcess::None;
	}

	bool FAtomEventLogTraceProvider::ProcessMessages()
	{
		auto AddEntryFunc = [this](const FAtomEventLogMessage& Msg)
		{
			TSharedPtr<FAtomEventLogDashboardEntry>* ToReturn = nullptr;
			UpdateRuntimeEntry(Msg.RuntimeID, Msg.MessageID, [&ToReturn, &Msg, this](TSharedPtr<FAtomEventLogDashboardEntry>& Entry)
			{
				if (!Entry.IsValid())
				{
					Entry = CreateNewEntry(Msg);
				}
				else
				{
#if WITH_EDITOR
					UE_LOG(LogCriWareAtomInsights, Warning, TEXT("Duplicate entry processed inside FAtomEventLogTraceProvider - each entry should be unique"));
#endif // WITH_EDITOR
					Entry->Timestamp = Msg.Timestamp;
				}

				ToReturn = &Entry;
			});

			return ToReturn;
		};

		ProcessMessageQueue<FAtomEventLogMessage>(TraceMessages.AtomEventLogMessages, AddEntryFunc,
		[](const FAtomEventLogMessage& Msg, TSharedPtr<FAtomEventLogDashboardEntry>* OutEntry)
		{
			// Do nothing
		});

		return true;
	}

	bool FAtomEventLogTraceProvider::ProcessManuallyUpdatedEntries()
	{
		if (!bCacheChunksUpdated)
		{
			return false;
		}

#if !WITH_EDITOR
		if (!ICriWareAtomInsightsModule::IsLiveSession())
		{
			// Don't update the caching and processing status if the cache isn't limited (i.e. loading in a .utrace file)
			bCacheChunksUpdated = false;
			return false;
		}
#endif // !WITH_EDITOR

		const double AboutToBeDeletedTimestamp = GetAboutToBeDeletedFromCacheTimeThreshold();

		FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();

		const uint32 HalfNumChunks = CacheManager.GetNumChunks() / 2;
		ensure(HalfNumChunks > 0u);
		if (HalfNumChunks == 0u)
		{
			return false;
		}

		bool bAnyEntriesRemoved = false;
		for (auto& [RuntimeID, MessageIDToDashboardEntryMap] : RuntimeDataMap)
		{
			TArray<uint32> MessagesToRemove;
			MessagesToRemove.Reserve(MessageIDToDashboardEntryMap.Num() / HalfNumChunks); // Reserve 2x average num messages per chunk to give us some wiggle room

			for (auto& [MessageID, DashboardEntry] : MessageIDToDashboardEntryMap)
			{
				if (DashboardEntry->Timestamp < CacheStartTimestamp)
				{
					MessagesToRemove.Add(MessageID);
				}
				else if (DashboardEntry->Timestamp <= AboutToBeDeletedTimestamp)
				{
					DashboardEntry->CachedState = EAtomEventCacheState::NextToBeDeleted;
					DashboardEntry->bCacheStatusIsDirty = true; // Mark as dirty so UI will update deleted rows and cache status icon at the same time
				}
				else
				{
					break;
				}
			}

			for (const uint32 MessageID : MessagesToRemove)
			{
				MessageIDToDashboardEntryMap.Remove(MessageID);
			}

			bAnyEntriesRemoved = bAnyEntriesRemoved || MessagesToRemove.Num() > 0;
		}

		bCacheChunksUpdated = false;
		return bAnyEntriesRemoved;
	}

	TSharedPtr<FAtomEventLogDashboardEntry> FAtomEventLogTraceProvider::CreateNewEntry(const FAtomEventLogMessage& Msg)
	{
		TSharedPtr<FAtomEventLogDashboardEntry> Entry = MakeShared<FAtomEventLogDashboardEntry>();

		Entry->MessageID = Msg.MessageID;
		Entry->RuntimeID = Msg.RuntimeID;
		Entry->Timestamp = Msg.Timestamp;
		Entry->PlayOrder = Msg.PlayOrder;
		Entry->CategoryName = Msg.CategoryName;
		Entry->Category = Msg.CategoryType;
		Entry->EventName = Msg.EventName;
		Entry->Name = Msg.AssetPath;

		// If this message did not provide an actor label, the object may have been destroying when the message was sent
		// Try to locate the actor label using the play order ID
		if (Msg.ActorLabel.IsEmpty())
		{
			if (const FActorInformation* FoundActorInfo = PlayOrderToActorInfoMap.Find(Entry->PlayOrder))
			{
				Entry->ActorLabel = *FoundActorInfo->ActorLabel;
#if WITH_EDITOR
				Entry->ActorIconName = FoundActorInfo->ActorIconName;
#else
				Entry->ActorIconName = NAME_None;
#endif // WITH_EDITOR
			}
			else
			{
				Entry->ActorLabel = LOCTEXT("AtomEventLog_None", "None").ToString();
				Entry->ActorIconName = NAME_None;
			}
		}
		else
		{
			Entry->ActorLabel = Msg.ActorLabel;

#if WITH_EDITOR
			Entry->ActorIconName = FName(Msg.ActorIconName);
#else
			Entry->ActorIconName = NAME_None;
#endif // WITH_EDITOR
			
			// Cache the actor information associated with this PlayOrder ID so we can look it up later
			PlayOrderToActorInfoMap.Add(Entry->PlayOrder, FActorInformation{ Msg.ActorLabel, FName(Msg.ActorIconName), Msg.RuntimeID });
		}

		return Entry;
	}

	void FAtomEventLogTraceProvider::OnCacheChunkOverwritten(const double NewCacheStartTimestamp)
	{
		CacheStartTimestamp = NewCacheStartTimestamp;
		bCacheChunksUpdated = true;
	}

	double FAtomEventLogTraceProvider::GetAboutToBeDeletedFromCacheTimeThreshold() const
	{
		FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();

		constexpr int32 NumChunksDeletedAtOnce = 1;

		const int32 NumUsedChunks = CacheManager.GetNumUsedChunks();
		const int32 MaxNumChunks = CacheManager.GetNumChunks();

		ensure(MaxNumChunks > NumChunksDeletedAtOnce);
		if (MaxNumChunks <= NumChunksDeletedAtOnce)
		{
			return TNumericLimits<double>::Lowest();
		}

		// We don't mark anything as leaving the cache if the cache isn't close to overwriting chunks yet
		if (NumUsedChunks < (MaxNumChunks - NumChunksDeletedAtOnce))
		{
			return TNumericLimits<double>::Lowest();
		}

		const int32 BeingDeletedChunkIndex = NumUsedChunks - MaxNumChunks + NumChunksDeletedAtOnce - 1;

		const FAtomCachedMessageChunk* const NextToBeDeletedChunk = BeingDeletedChunkIndex >= 0 ? CacheManager.GetChunk(BeingDeletedChunkIndex) : nullptr;

		return NextToBeDeletedChunk ? NextToBeDeletedChunk->GetChunkTimeRangeEnd() : TNumericLimits<double>::Lowest();
	}

	void FAtomEventLogTraceProvider::ClearActiveAtomRuntimeEntries()
	{
#if WITH_EDITOR
		const ICriWareAtomInsightsModule& AtomInsightsModule = ICriWareAtomInsightsModule::GetEditorChecked();
		const FAtomRuntimeId AtomRuntimeID = AtomInsightsModule.GetRuntimeID();
#else
		const FAtomRuntimeId AtomRuntimeID = GetAtomRuntimeIDFromRuntimeDataMap();
#endif // WITH_EDITOR

		for (auto It = PlayOrderToActorInfoMap.CreateIterator(); It; ++It)
		{
			if (It.Value().AtomRuntimeID == AtomRuntimeID)
			{
				It.RemoveCurrent();
			}
		}

		Super::ClearActiveAtomRuntimeEntries();
	}
} // namespace

#undef LOCTEXT_NAMESPACE