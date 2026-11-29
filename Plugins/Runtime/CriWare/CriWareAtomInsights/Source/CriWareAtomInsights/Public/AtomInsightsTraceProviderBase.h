
#pragma once

#include <atomic>
#include "Containers/Ticker.h"
#include "Modules/ModuleManager.h"
#include "Templates/SharedPointer.h"
#include "Trace/Analyzer.h"
#include "TraceServices/Model/AnalysisSession.h"
#include "UObject/NameTypes.h"
#if WITH_EDITOR
#include "ProfilingDebugging/TraceAuxiliary.h"
#endif // WITH_EDITOR

#include "AtomInsightsTypes.h"
#include "ICriWareAtomInsightsModule.h"
#include "IAtomInsightsTraceModule.h"
#include "Messages/AnalyzerMessageQueue.h"
#include "Cache/AtomInsightsCacheManager.h"
#include "Cache/IAtomCachedMessage.h"
#if WITH_EDITOR
#include "Atom/AtomRuntimeManager.h"
#endif // WITH_EDITOR

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace Atom::Insights
{
	enum class ECacheAndProcess;

	class FTraceProviderBase : public TraceServices::IProvider, public TraceServices::IEditableProvider
	{
	public:

		FTraceProviderBase() = delete;
		CRI_API explicit FTraceProviderBase(FName InName);

		CRI_API virtual ~FTraceProviderBase();

		virtual UE::Trace::IAnalyzer* ConstructAnalyzer(TraceServices::IAnalysisSession& InSession) = 0;
		CRI_API FName GetName() const;

		virtual void Reset()
		{
			LastUpdateID = 0;
			LastMessageID = 0;
		}

		virtual void OnTraceChannelsEnabled()
		{
			LastUpdateID = 0;
			LastMessageID = 0;
		}

		virtual bool ProcessMessages()
		{
			LastUpdateID = LastMessageID;
			return true;
		}

		virtual bool ProcessManuallyUpdatedEntries()
		{
			return false;
		};

		uint64 GetLastUpdateID() const
		{
			return LastUpdateID;
		}

		bool IsUpdated() const
		{
			return GetLastMessageID() == LastUpdateID;
		}

		bool ShouldForceUpdate() const
		{
			return bForceUpdate;
		}

		void ResetShouldForceUpdate()
		{
			bForceUpdate = false;
		}

#if !WITH_EDITOR
		virtual void InitSessionCachedMessages(TraceServices::IAnalysisSession& InSession) {}
#endif // !WITH_EDITOR

		virtual void OnTimingViewTimeMarkerChanged(double TimeMarker) { ++LastMessageID; };
		virtual void OnTimeControlMethodReset() {};

		CRI_API ECacheAndProcess GetMessageCacheAndProcessingStatus() const;
		CRI_API void ResetMessageProcessType();

	protected:
		class FTraceAnalyzerBase : public UE::Trace::IAnalyzer
		{
		public:

			CRI_API FTraceAnalyzerBase(TSharedRef<FTraceProviderBase> InProvider);
			virtual ~FTraceAnalyzerBase() = default;

			CRI_API virtual void OnAnalysisBegin(const FOnAnalysisContext& Context) override;

		protected:
			CRI_API virtual bool OnEventSuccess(uint16 RouteID, EStyle Style, const FOnEventContext& Context);
			CRI_API virtual bool OnEventFailure(uint16 RouteID, EStyle Style, const FOnEventContext& Context);

			// Override in derived to handle incoming trace messages
			CRI_API virtual bool OnHandleEvent(uint16 RouteID, EStyle Style, const FOnEventContext& Context) = 0;

			CRI_API bool ShouldIgnoreNewEvents() const;
			CRI_API virtual bool ShouldProcessNewEvents() const;

			template <typename TProviderType>
			TProviderType& GetProvider()
			{
				return *StaticCastSharedRef<TProviderType>(Provider);
			}

			template <typename TProviderType>
			const TProviderType& GetProvider() const
			{
				return *StaticCastSharedRef<TProviderType>(Provider);
			}

			// Will cache a message, and add it to the provided OutMessageQueue for processing
			template <TIsAtomCacheableMessage T>
			void CacheMessage(const FOnEventContext& Context, TAnalyzerMessageQueue<T>& OutMessageQueue)
			{
				TSharedPtr<T> Message = MakeShared<T>(Context);
				AddMessageToCache(MoveTemp(Message), OutMessageQueue);
			}

			// Will only add the message to the provided OutMessageQueue for processing, leaving the cache
			// untouched. Use for messages another provider already caches, as the cache is shared: caching
			// them again would store the same message twice.
			template <typename T>
			void AddMessageToQueue(const FOnEventContext& Context, TAnalyzerMessageQueue<T>& OutMessageQueue)
			{
				if (ShouldProcessNewEvents())
				{
					OutMessageQueue.Enqueue(T(Context));
				}
			}

		private:
			CRI_API virtual bool OnEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context) override;

			bool HandleChannelAnnounceEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context);
			bool HandleChannelToggleEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context);

			template <TIsAtomCacheableMessage T>
			void AddMessageToCache(TSharedPtr<T>&& Message, TAnalyzerMessageQueue<T>& OutMessageQueue)
			{
				CacheManager.AddMessageToCache(Message);

				if (ShouldProcessNewEvents())
				{
					T MessageCopy = *Message;
					OutMessageQueue.Enqueue(MoveTemp(MessageCopy));
				}
			}

			TSharedRef<FTraceProviderBase> Provider;
			FAtomInsightsCacheManager& CacheManager;

			enum : uint16
			{
				RouteID_ChannelAnnounce = TNumericLimits<uint16>::Max() - 1u,
				RouteID_ChannelToggle = TNumericLimits<uint16>::Max()
			};

			TOptional<uint32> AtomChannelID;
			TOptional<uint32> AtomMixerChannelID;

			bool bAtomChannelIsEnabled = false;
			bool bAtomMixerChannelIsEnabled = false;
		};

		uint64 GetLastMessageID() const
		{
			return LastMessageID;
		}

		CRI_API virtual bool IsMessageProcessingPaused() const;

		uint64 LastUpdateID = 0;
		bool bForceUpdate = false;

	private:
		std::atomic<uint64> LastMessageID { 0 };
		FName Name;

		friend class FTraceAnalyzerBase;
	};

	template<typename EntryKey, typename EntryType /* = IDashboardDataViewEntry */>
	class TRuntimeDataMapTraceProvider : public FTraceProviderBase
	{
	public:

		using KeyType = EntryKey;
		using ValueType = EntryType;

		using FRuntimeData = TSortedMap<EntryKey, EntryType>;
		using FEntryPair = TPair<EntryKey, EntryType>;

		TRuntimeDataMapTraceProvider(FName InName)
			: FTraceProviderBase(InName)
		{
			TickerHandle = FTSTicker::GetCoreTicker().AddTicker(*InName.ToString(), 0.0f, [this](float DeltaTime)
			{
				if (LastUpdateID != GetLastMessageID())
				{
					ProcessMessages();
				}
				LastUpdateID = GetLastMessageID();

				const bool bShouldForceUpdate = ProcessManuallyUpdatedEntries();
				if (bShouldForceUpdate)
				{
					bForceUpdate = true;
				}

				return true;
			});

#if WITH_EDITOR
			RegisterDelegates();
#endif // WITH_EDITOR
		}

		virtual ~TRuntimeDataMapTraceProvider()
		{
#if WITH_EDITOR
			UnregisterDelegates();
#endif // WITH_EDITOR

			FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
		}

		const TMap<FAtomRuntimeId, FRuntimeData>& GetRuntimeDataMap() const
		{
			return RuntimeDataMap;
		}

		const FRuntimeData* FindFilteredRuntimeData() const
		{
#if WITH_EDITOR
			const ICriWareAtomInsightsModule& AtomInsightsModule = ICriWareAtomInsightsModule::GetEditorChecked();
			const FAtomRuntimeId AtomRuntimeID = AtomInsightsModule.GetRuntimeID();
#else
			const FAtomRuntimeId AtomRuntimeID = GetAtomRuntimeIDFromRuntimeDataMap();
#endif // WITH_EDITOR

			return RuntimeDataMap.Find(AtomRuntimeID);
		}

		virtual void ClearActiveAtomRuntimeEntries()
		{
#if WITH_EDITOR
			const ICriWareAtomInsightsModule& AtomInsightsModule = ICriWareAtomInsightsModule::GetEditorChecked();
			const FAtomRuntimeId AtomRuntimeID = AtomInsightsModule.GetRuntimeID();
#else
			const FAtomRuntimeId AtomRuntimeID = GetAtomRuntimeIDFromRuntimeDataMap();
#endif // WITH_EDITOR

			RuntimeDataMap.Remove(AtomRuntimeID);
		}

	protected:
		using Super = TRuntimeDataMapTraceProvider<EntryKey, EntryType>;

		TMap<FAtomRuntimeId, FRuntimeData> RuntimeDataMap;

		virtual void Reset() override
		{
			RuntimeDataMap.Empty();
			FTraceProviderBase::Reset();
		}

		virtual void OnTraceChannelsEnabled() override
		{
			RuntimeDataMap.Empty();
			FTraceProviderBase::OnTraceChannelsEnabled();
		}

		template <typename TMsgType>
		void ProcessMessageQueue(
			TAnalyzerMessageQueue<TMsgType>& InQueue,
			TFunctionRef<EntryType*(const TMsgType&)> GetEntry,
			TFunctionRef<void(const TMsgType&, EntryType*)> ProcessEntry
		)
		{
#if WITH_EDITOR
			if (bIsTraceActive)
#endif // WITH_EDITOR
			{
				TArray<TMsgType> Messages = InQueue.DequeueAll();
				for (const TMsgType& Msg : Messages)
				{
					EntryType* Entry = GetEntry(Msg);
					ProcessEntry(Msg, Entry);
				};
			}
		}

		EntryType* FindRuntimeEntry(FAtomRuntimeId InRuntimeID, const EntryKey& InKey)
		{
			if (FRuntimeData* Entry = RuntimeDataMap.Find(InRuntimeID))
			{
				return Entry->Find(InKey);
			}

			return nullptr;
		}

		const EntryType* FindRuntimeEntry(FAtomRuntimeId InRuntimeID, const EntryKey& InKey) const
		{
			if (const FRuntimeData* Entry = RuntimeDataMap.Find(InRuntimeID))
			{
				return Entry->Find(InKey);
			}

			return nullptr;
		}

		FRuntimeData* FindFilteredRuntimeData()
		{
#if WITH_EDITOR
			const ICriWareAtomInsightsModule& AtomInsightsModule = ICriWareAtomInsightsModule::GetEditorChecked();
			const FAtomRuntimeId AtomRuntimeID = AtomInsightsModule.GetRuntimeID();
#else
			const FAtomRuntimeId AtomRuntimeID = GetAtomRuntimeIDFromRuntimeDataMap();
#endif // WITH_EDITOR

			return RuntimeDataMap.Find(AtomRuntimeID);
		}

		bool RemoveRuntimeEntry(FAtomRuntimeId InRuntimeID, const EntryKey& InKey)
		{
			if (FRuntimeData* RuntimeData = RuntimeDataMap.Find(InRuntimeID))
			{
				if (RuntimeData->Remove(InKey) > 0)
				{
					if (RuntimeData->IsEmpty())
					{
						RuntimeDataMap.Remove(InRuntimeID);
					}

					return true;
				}
			}

			return false;
		}

		void UpdateRuntimeEntry(FAtomRuntimeId InRuntimeID, const EntryKey& InKey, TFunctionRef<void(EntryType&)> InEntryMutator)
		{
			FRuntimeData& RuntimeData = RuntimeDataMap.FindOrAdd(InRuntimeID);
			EntryType& Entry = RuntimeData.FindOrAdd(InKey);
			InEntryMutator(Entry);
		}

#if !WITH_EDITOR
		const uint32 GetAtomRuntimeIDFromRuntimeDataMap() const
		{
			// In Atom Insights for Unreal Insights we don't have access to the Atom Runtime Manager, 
			// we need to extract the AtomRuntimeID from the already recorded trace info stored in RuntimeDataMap
			uint32 AtomRuntimeID = 1; // 1 is the default Atom runtime ID

			for (const auto& [RuntimeID, RuntimeData] : RuntimeDataMap)
			{
				if (RuntimeID > AtomRuntimeID)
				{
					AtomRuntimeID = RuntimeID;
				}
			}

			return AtomRuntimeID;
		}
#endif // !WITH_EDITOR

	private:

#if WITH_EDITOR
		void RegisterDelegates()
		{
			FTraceAuxiliary::OnTraceStarted.AddRaw(this, &TRuntimeDataMapTraceProvider::OnTraceStarted);
			FTraceAuxiliary::OnTraceStopped.AddRaw(this, &TRuntimeDataMapTraceProvider::OnTraceStopped);
			FAtomRuntimeManagerDelegates::OnAtomRuntimeCreated.AddRaw(this, &TRuntimeDataMapTraceProvider::OnAtomRuntimeCreated);
			//FAtomRuntimeManagerDelegates::OnAtomRuntimeDestroyed.AddRaw(this, &TRuntimeDataMapTraceProvider::OnAtomRuntimeDestroyed);
		}

		void UnregisterDelegates()
		{
			FAtomRuntimeManagerDelegates::OnAtomRuntimeDestroyed.RemoveAll(this);
			FTraceAuxiliary::OnTraceStopped.RemoveAll(this);
			FTraceAuxiliary::OnTraceStarted.RemoveAll(this);
		}

		void OnTraceStarted(FTraceAuxiliary::EConnectionType InTraceType, const FString& InTraceDestination)
		{
			bIsTraceActive = true;
		}

		void OnTraceStopped(FTraceAuxiliary::EConnectionType InTraceType, const FString& InTraceDestination)
		{
			bIsTraceActive = false;
		}

		void OnAtomRuntimeCreated(FAtomRuntimeId InRuntimeID)
		{
			// Check if old audio device data needs to be removed from DeviceDataMap
			if (const FAtomRuntimeManager* RuntimeManager = FAtomRuntimeManager::Get())
			{
				for (auto It = RuntimeDataMap.CreateIterator(); It; ++It)
				{
					if (!RuntimeManager->IsValidAtomRuntime(It.Key()))
					{
						It.RemoveCurrent();
					}
				}
			}
		}

		//void OnAtomRuntimeDestroyed(FAtomRuntimeId InRuntimeID)
		//{
		//	RuntimeDataMap.Remove(InRuntimeID);
		//	Reset();
		//}
#endif // WITH_EDITOR

#if WITH_EDITOR
		bool bIsTraceActive = false;
#endif // WITH_EDITOR

		FTSTicker::FDelegateHandle TickerHandle;
	};
} // namespace

#undef CRI_API
