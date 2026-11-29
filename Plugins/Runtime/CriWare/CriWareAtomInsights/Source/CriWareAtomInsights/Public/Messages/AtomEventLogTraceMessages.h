
#pragma once

#include "Trace/Analyzer.h"

#include "AtomInsightsTypes.h"
#include "Cache/IAtomCachedMessage.h"
#include "Messages/AnalyzerMessageQueue.h"
#include "SoundTraceMessages.h"
#include "Views/TableDashboardViewFactory.h"

#if !WITH_EDITOR
#include "Common/PagedArray.h"
#include "TraceServices/Model/AnalysisSession.h"
#endif // !WITH_EDITOR

namespace Atom::Insights
{
	enum class EAtomEventLogSoundCategory : uint8
	{
		None,
		SoundCue,
		SoundWave,
		ExternalSource,
		ProceduralSource
	};

	enum class EAtomEventCacheState : uint8
	{
		Cached,
		NextToBeDeleted
	};

	struct FAtomEventLogMessage : public IAtomCachedMessage
	{
		FAtomEventLogMessage() = default;
		FAtomEventLogMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override;
		virtual uint64 GetID() const override { return PlayOrder; }
		virtual const FName GetMessageName() const override;

		FAtomRuntimeId RuntimeID = INDEX_NONE;
		uint32 MessageID = INDEX_NONE;
		uint32 PlayOrder = INDEX_NONE;

		FString EventName;
		FString AssetPath;
		FString ActorLabel;
		FString ActorIconName;
		FString CategoryName;

		EAtomEventLogSoundCategory CategoryType;
	};

	class FAtomEventLogDashboardEntry : public FSoundAssetDashboardEntry
	{
	public:
		FAtomEventLogDashboardEntry() = default;
		virtual ~FAtomEventLogDashboardEntry() = default;

		virtual bool IsValid() const override
		{
			return MessageID != static_cast<uint32>(INDEX_NONE);
		}

		uint32 MessageID = INDEX_NONE;

		FString EventName;
		FString ActorLabel;
		FName ActorIconName;
		FString CategoryName;

		EAtomEventLogSoundCategory Category = EAtomEventLogSoundCategory::None;

		EAtomEventCacheState CachedState = EAtomEventCacheState::Cached;
		bool bCacheStatusIsDirty = false;
	};

	class FAtomEventLogMessages
	{
		TAnalyzerMessageQueue<FAtomEventLogMessage> AtomEventLogMessages;

		friend class FAtomEventLogTraceProvider;
	};
} // namespace
