
#include "Messages/AtomEventLogTraceMessages.h"

namespace Atom::Insights
{
    FAtomEventLogMessage::FAtomEventLogMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
    {
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		static uint32 MessageIDTracker = 0u;
		MessageID = MessageIDTracker++;

		RuntimeID = static_cast<FAtomRuntimeId>(EventData.GetValue<uint32>("RuntimeID"));
		Timestamp = InContext.EventTime.AsSeconds(EventData.GetValue<uint64>("Timestamp"));
		PlayOrder = EventData.GetValue<uint32>("PlayOrder");

		EventData.GetString("EventLogName", EventName);
		EventData.GetString("AssetPath", AssetPath);
		EventData.GetString("ActorLabel", ActorLabel);
		EventData.GetString("ActorIconName", ActorIconName);
		EventData.GetString("SoundClassName", CategoryName);

		if (CategoryName == SoundClassNames::SoundCue)
		{
			CategoryType = EAtomEventLogSoundCategory::SoundCue;
		}
		else if (CategoryName == SoundClassNames::SoundWave)
		{
			CategoryType = EAtomEventLogSoundCategory::SoundWave;
		}
		else if (CategoryName == SoundClassNames::ExternalSound)
		{
			CategoryType = EAtomEventLogSoundCategory::ExternalSource;
		}
		else if (CategoryName == SoundClassNames::SoundWaveProcedural)
		{
			CategoryType = EAtomEventLogSoundCategory::ProceduralSource;
		}
		else
		{
			CategoryType = EAtomEventLogSoundCategory::None;
		}
    }

	uint32 FAtomEventLogMessage::GetSizeOf() const
	{
		// Start with the fixed size of the struct
		uint32 MemorySize = sizeof(FAtomEventLogMessage);

		// Add any dynamically sized members
		MemorySize += EventName.GetAllocatedSize();
		MemorySize += AssetPath.GetAllocatedSize();
		MemorySize += ActorLabel.GetAllocatedSize();
		MemorySize += ActorIconName.GetAllocatedSize();
		MemorySize += CategoryName.GetAllocatedSize();

		return MemorySize;
	}

	const FName FAtomEventLogMessage::GetMessageName() const
	{
		static const FLazyName EventLogName = "EventLog";
		return EventLogName;
	}
}