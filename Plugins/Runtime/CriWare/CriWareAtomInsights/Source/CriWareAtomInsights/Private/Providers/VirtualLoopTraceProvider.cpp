// Copyright Epic Games, Inc. All Rights Reserved.
#include "Providers/VirtualLoopTraceProvider.h"

#include "Async/ParallelFor.h"
#include "Trace/Analyzer.h"
#include "TraceServices/Model/AnalysisSession.h"

#include "CriWareAtomInsightsModule.h"
#include "Cache/AtomInsightsCacheManager.h"

namespace Atom::Insights
{
	namespace FVirtualLoopTraceProviderPrivate
	{
	}

	FName FVirtualLoopTraceProvider::GetName_Static()
	{
		return "AtomVirtualLoopProvider";
	}

	void FVirtualLoopTraceProvider::OnTimingViewTimeMarkerChanged(double TimeMarker)
	{

		// Helper lambdas
		auto ProcessVirtualizeMessage = [this](const FVirtualLoopVirtualizeMessage& VirtualizeCachedMessage)
		{
			UpdateRuntimeEntry(VirtualizeCachedMessage.RuntimeID, VirtualizeCachedMessage.PlayOrder, [&VirtualizeCachedMessage](TSharedPtr<FVirtualLoopDashboardEntry>& Entry)
			{
				if (!Entry.IsValid())
				{
					Entry = MakeShared<FVirtualLoopDashboardEntry>();
					Entry->RuntimeID  = VirtualizeCachedMessage.RuntimeID;
					Entry->PlayOrder = VirtualizeCachedMessage.PlayOrder;
				}
				
				Entry->Timestamp = VirtualizeCachedMessage.Timestamp;

				Entry->Name        = *VirtualizeCachedMessage.Name;
				Entry->ComponentID = VirtualizeCachedMessage.ComponentID;
			});
		};

		auto ProcessStopOrRealizeMessage = [this](const FVirtualLoopStopOrRealizeMessage& StopOrRealizeCachedMessage)
		{
			auto* OutEntry = FindRuntimeEntry(StopOrRealizeCachedMessage.RuntimeID, StopOrRealizeCachedMessage.PlayOrder);
			
			if (OutEntry && (*OutEntry)->Timestamp < StopOrRealizeCachedMessage.Timestamp)
			{
				RemoveRuntimeEntry(StopOrRealizeCachedMessage.RuntimeID, StopOrRealizeCachedMessage.PlayOrder);
			}
		};

		// Process cached messages
		RuntimeDataMap.Empty();

		const FAtomInsightsCacheManager& CacheManager = FCriWareAtomInsightsModule::GetChecked().GetCacheManager();

		// Virtualize cached messages
		CacheManager.IterateTo<FVirtualLoopVirtualizeMessage>(VirtualLoopMessageNames::Virtualize, TimeMarker, [&ProcessVirtualizeMessage](const FVirtualLoopVirtualizeMessage& VirtualizeCachedMessage)
		{
			ProcessVirtualizeMessage(VirtualizeCachedMessage);
		});

		// Stop or realize cached messages
		CacheManager.IterateTo<FVirtualLoopStopOrRealizeMessage>(VirtualLoopMessageNames::StopOrRealize, TimeMarker, [&ProcessStopOrRealizeMessage](const FVirtualLoopStopOrRealizeMessage& StopOrRealizeCachedMessage)
		{
			ProcessStopOrRealizeMessage(StopOrRealizeCachedMessage);
		});

		CollectParamsForTimestamp(TimeMarker);

		// Call parent method to update LastMessageId
		FTraceProviderBase::OnTimingViewTimeMarkerChanged(TimeMarker);
	}

	void FVirtualLoopTraceProvider::CollectParamsForTimestamp(const double InTimeMarker)
	{
		using namespace FVirtualLoopTraceProviderPrivate;

		const FRuntimeData* RuntimeData = FindFilteredRuntimeData();
		if (RuntimeData == nullptr)
		{
			return;
		}

		// Collect update messages from virtualized sounds (based on active sounds's PlayOrder)
		struct CachedEntryInfo
		{
			TOptional<FVirtualLoopUpdateMessage> UpdateMessage;
		};

		TArray<uint32> PlayOrderArray;
		RuntimeData->GenerateKeyArray(PlayOrderArray);

		TArray<CachedEntryInfo> CachedEntryInfos;
		CachedEntryInfos.SetNum(PlayOrderArray.Num());

		const FAtomInsightsCacheManager& CacheManager = FCriWareAtomInsightsModule::GetChecked().GetCacheManager();

		ParallelFor(PlayOrderArray.Num(), [&PlayOrderArray, &CachedEntryInfos, &CacheManager, InTimeMarker, this](const int32 Index)
		{
			const uint32 PlayOrder = PlayOrderArray[Index];

			const FVirtualLoopUpdateMessage* FoundUpdateCachedMessage = CacheManager.FindClosestMessage<FVirtualLoopUpdateMessage>(VirtualLoopMessageNames::Update, InTimeMarker, PlayOrder);

			if (FoundUpdateCachedMessage)
			{
				CachedEntryInfos[Index].UpdateMessage = *FoundUpdateCachedMessage;
			}
		});

		// Update the device entries with the collected info
		for (const CachedEntryInfo& CachedEntryInfo : CachedEntryInfos)
		{
			if (CachedEntryInfo.UpdateMessage.IsSet())
			{
				const FVirtualLoopUpdateMessage& VirtualLoopUpdateMessage = CachedEntryInfo.UpdateMessage.GetValue();

				UpdateRuntimeEntry(VirtualLoopUpdateMessage.RuntimeID, VirtualLoopUpdateMessage.PlayOrder, [&VirtualLoopUpdateMessage](TSharedPtr<FVirtualLoopDashboardEntry>& Entry)
				{
					if (ensure(Entry.IsValid()))
					{
						Entry->Timestamp = VirtualLoopUpdateMessage.Timestamp;

						Entry->PlaybackTime    = VirtualLoopUpdateMessage.PlaybackTime;
						Entry->TimeVirtualized = VirtualLoopUpdateMessage.TimeVirtualized;
						Entry->UpdateInterval  = VirtualLoopUpdateMessage.UpdateInterval;
						Entry->Location        = FVector{ VirtualLoopUpdateMessage.LocationX, VirtualLoopUpdateMessage.LocationY, VirtualLoopUpdateMessage.LocationZ };
						Entry->Rotator         = FRotator{ VirtualLoopUpdateMessage.RotatorPitch, VirtualLoopUpdateMessage.RotatorYaw, VirtualLoopUpdateMessage.RotatorRoll };
					}
				});
			}
		}
	}

	bool FVirtualLoopTraceProvider::ProcessMessages()
	{
		auto RemoveEntryFunc = [this](const FVirtualLoopStopOrRealizeMessage& Msg, TSharedPtr<FVirtualLoopDashboardEntry>* OutEntry)
		{

			if (OutEntry && (*OutEntry)->Timestamp < Msg.Timestamp)
			{
				RemoveRuntimeEntry(Msg.RuntimeID, Msg.PlayOrder);
			}
		};

		auto GetEntryFunc = [this](const FVirtualLoopMessageBase& Msg)
		{
			return FindRuntimeEntry(Msg.RuntimeID, Msg.PlayOrder);
		};

		auto BumpEntryFunc = [this](const FVirtualLoopMessageBase& Msg)
		{
			TSharedPtr<FVirtualLoopDashboardEntry>* ToReturn = nullptr;
			UpdateRuntimeEntry(Msg.RuntimeID, Msg.PlayOrder, [&ToReturn, &Msg](TSharedPtr<FVirtualLoopDashboardEntry>& Entry)
			{
				if (!Entry.IsValid())
				{
					Entry = MakeShared<FVirtualLoopDashboardEntry>();
					Entry->RuntimeID  = Msg.RuntimeID;
					Entry->PlayOrder = Msg.PlayOrder;
				}
				Entry->Timestamp = Msg.Timestamp;

				ToReturn = &Entry;
			});

			return ToReturn;
		};

		ProcessMessageQueue<FVirtualLoopVirtualizeMessage>(TraceMessages.VirtualizeMessages,
		BumpEntryFunc,
		[this](const FVirtualLoopVirtualizeMessage& Msg, TSharedPtr<FVirtualLoopDashboardEntry>* OutEntry)
		{

			FVirtualLoopDashboardEntry& EntryRef = *OutEntry->Get();
			EntryRef.Name = Msg.Name;
			EntryRef.ComponentID = Msg.ComponentID;
		});

		ProcessMessageQueue<FVirtualLoopUpdateMessage>(TraceMessages.UpdateMessages,
		GetEntryFunc,
		[this](const FVirtualLoopUpdateMessage& Msg, TSharedPtr<FVirtualLoopDashboardEntry>* OutEntry)
		{

			if (OutEntry)
			{
				FVirtualLoopDashboardEntry& EntryRef = *OutEntry->Get();
				EntryRef.PlaybackTime = Msg.PlaybackTime;
				EntryRef.TimeVirtualized = Msg.TimeVirtualized;
				EntryRef.UpdateInterval = Msg.UpdateInterval;
				EntryRef.Location = FVector{ Msg.LocationX, Msg.LocationY, Msg.LocationZ };
				EntryRef.Rotator = FRotator{ Msg.RotatorPitch, Msg.RotatorYaw, Msg.RotatorRoll };
			}
		});

		ProcessMessageQueue<FVirtualLoopStopOrRealizeMessage>(TraceMessages.StopOrRealizeMessages, GetEntryFunc, RemoveEntryFunc);

		return true;
	}

	UE::Trace::IAnalyzer* FVirtualLoopTraceProvider::ConstructAnalyzer(TraceServices::IAnalysisSession& InSession)
	{
		class FVirtualLoopTraceAnalyzer : public FTraceAnalyzerBase
		{
		public:
			FVirtualLoopTraceAnalyzer(TSharedRef<FVirtualLoopTraceProvider> InProvider, TraceServices::IAnalysisSession& InSession)
				: FTraceAnalyzerBase(InProvider)
				, Session(InSession)
			{
			}

			virtual void OnAnalysisBegin(const FOnAnalysisContext& Context) override
			{
				FTraceAnalyzerBase::OnAnalysisBegin(Context);

				UE::Trace::IAnalyzer::FInterfaceBuilder& Builder = Context.InterfaceBuilder;
				Builder.RouteEvent(RouteId_Stop,					"CriWareAtom", "VirtualLoopStopOrRealize");
				Builder.RouteEvent(RouteId_Update,					"CriWareAtom", "VirtualLoopUpdate");
				Builder.RouteEvent(RouteId_Virtualize,				"CriWareAtom", "VirtualLoopVirtualize");
				Builder.RouteEvent(RouteId_IsStillVirtualizedPing,	"CriWareAtom", "VirtualLoopIsVirtualizedPing");
			}

			virtual bool OnHandleEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context) override
			{
				LLM_SCOPE_BYNAME(TEXT("Insights/Atom::FVirtualLoopTraceAnalyzer"));

				FVirtualLoopMessages& Messages = GetProvider<FVirtualLoopTraceProvider>().TraceMessages;
				switch (RouteId)
				{
					case RouteId_Virtualize:
					case RouteId_IsStillVirtualizedPing:
					{
						CacheMessage<FVirtualLoopVirtualizeMessage>(Context, Messages.VirtualizeMessages);
						break;
					}

					case RouteId_Stop:
					{
						CacheMessage<FVirtualLoopStopOrRealizeMessage>(Context, Messages.StopOrRealizeMessages);
						break;
					}

					case RouteId_Update:
					{
						CacheMessage<FVirtualLoopUpdateMessage>(Context, Messages.UpdateMessages);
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
				RouteId_Virtualize,
				RouteId_Update,
				RouteId_Stop,
				RouteId_IsStillVirtualizedPing
			};

			TraceServices::IAnalysisSession& Session;
		};

		return new FVirtualLoopTraceAnalyzer(AsShared(), InSession);
	}
} // namespace UE::Audio::Insights
