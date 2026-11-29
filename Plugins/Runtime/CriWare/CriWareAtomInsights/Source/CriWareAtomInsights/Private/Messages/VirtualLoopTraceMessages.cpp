
#include "Messages/VirtualLoopTraceMessages.h"

namespace Atom::Insights
{
	namespace VirtualLoopMessageNames
	{
		extern const FName Virtualize    = "VirtualLoopVirtualize";
		extern const FName StopOrRealize = "VirtualLoopStopOrRealize";
		extern const FName Update        = "VirtualLoopUpdate";
	};

	// FVirtualLoopMessageBase
	FVirtualLoopMessageBase::FVirtualLoopMessageBase(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		RuntimeID = static_cast<FAtomRuntimeId>(EventData.GetValue<uint32>("RuntimeID"));
		Timestamp = InContext.EventTime.AsSeconds(EventData.GetValue<uint64>("Timestamp"));
		PlayOrder = EventData.GetValue<uint32>("PlayOrder");
	}

	// FVirtualLoopVirtualizeMessage
	FVirtualLoopVirtualizeMessage::FVirtualLoopVirtualizeMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FVirtualLoopMessageBase(InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		EventData.GetString("Name", Name);
		ComponentID = EventData.GetValue<uint64>("ComponentID");
	}
	
	uint32 FVirtualLoopVirtualizeMessage::GetSizeOf() const
	{
		// Fixed size of the struct
		uint32 MemorySize = sizeof(FVirtualLoopVirtualizeMessage);

		// Adde dynamically sized members
		MemorySize += Name.GetAllocatedSize();

		return MemorySize;
	}
	
	// FVirtualLoopStopOrRealizeMessage
	FVirtualLoopStopOrRealizeMessage::FVirtualLoopStopOrRealizeMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FVirtualLoopMessageBase(InContext)
	{
	}

	uint32 FVirtualLoopStopOrRealizeMessage::GetSizeOf() const
	{
		// Returning fixed size of the struct (no dynamically sized members in it)
		return sizeof(FVirtualLoopStopOrRealizeMessage);
	}

	// FVirtualLoopUpdateMessage
	FVirtualLoopUpdateMessage::FVirtualLoopUpdateMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FVirtualLoopMessageBase(InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		TimeVirtualized = EventData.GetValue<float>("TimeVirtualized");
		PlaybackTime = EventData.GetValue<float>("PlaybackTime");
		UpdateInterval = EventData.GetValue<float>("UpdateInterval");

		LocationX = EventData.GetValue<double>("LocationX");
		LocationY = EventData.GetValue<double>("LocationY");
		LocationZ = EventData.GetValue<double>("LocationZ");

		RotatorPitch = EventData.GetValue<double>("RotatorPitch");
		RotatorYaw = EventData.GetValue<double>("RotatorYaw");
		RotatorRoll = EventData.GetValue<double>("RotatorRoll");
	}

	uint32 FVirtualLoopUpdateMessage::GetSizeOf() const
	{
		// Returning fixed size of the struct (no dynamically sized members in it)
		return sizeof(FVirtualLoopUpdateMessage);
	}
} // namespace