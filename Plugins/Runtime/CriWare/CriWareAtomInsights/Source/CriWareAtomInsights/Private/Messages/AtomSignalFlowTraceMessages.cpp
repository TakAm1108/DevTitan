
#include "Messages/AtomSignalFlowTraceMessages.h"

namespace Atom::Insights
{
	namespace SignalFlowMessageNames
	{
		const FName SoundToBusSend = "SoundToBusSend";
		const FName SoundToAudioBusSend = "SoundToAudioBusSend";
		const FName SubmixToSubmixSend = "SubmixToSubmixSend";
	};

	namespace FSignalFlowDashboardEntryPrivate
	{
		constexpr uint32 DataPointsCapacity = 64u;
	}

	FSignalFlowSendMessageBase::FSignalFlowSendMessageBase(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		RuntimeID = EventData.GetValue<uint32>("RuntimeID");
		Timestamp = InContext.EventTime.AsSeconds(EventData.GetValue<uint64>("Timestamp"));
		SenderID = EventData.GetValue<uint32>("SenderID");

		const TArrayView<const uint32> ReceiverIDs = EventData.GetArrayView<uint32>("ReceiverIDs");
		const TArrayView<const float> SendLevels = EventData.GetArrayView<float>("SendLevels");
		if (ensure(ReceiverIDs.Num() == SendLevels.Num()))
		{
			const int32 NumSends = ReceiverIDs.Num();
			SendInfos.Reserve(NumSends);
			for (int32 SendIndex = 0; SendIndex < NumSends; ++SendIndex)
			{
				SendInfos.Add(FSendInfoPair{ ReceiverIDs[SendIndex], SendLevels[SendIndex] });
			}
		}
	}

	uint32 FSignalFlowSendMessageBase::GetSizeOf() const
	{
		return sizeof(FSignalFlowSendMessageBase) + SendInfos.GetAllocatedSize();
	}

	FSubmixToSubmixSendMessage::FSubmixToSubmixSendMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		RuntimeID = static_cast<FAtomRuntimeId>(EventData.GetValue<uint32>("RuntimeID"));
		Timestamp = InContext.EventTime.AsSeconds(EventData.GetValue<uint64>("Timestamp"));
		SenderID = EventData.GetValue<uint32>("SenderID");
		ReceiverID = EventData.GetValue<uint32>("ReceiverID");
		SendLevel = EventData.GetValue<float>("SendLevel");

#if WITH_EDITORONLY_DATA
		SendType = EventData.GetValue<uint8>("SendType");
#endif // WITH_EDITORONLY_DATA
	}

	FSignalFlowDashboardEntry::FSignalFlowDashboardEntry()
		: AmplitudeDataRange(FSignalFlowDashboardEntryPrivate::DataPointsCapacity, 0.0f)
		, NumConsecutiveSilentAmplitudeValues(FSignalFlowDashboardEntryPrivate::DataPointsCapacity)
	{
	}

	void FSignalFlowDashboardEntry::WriteNewAmplitudeValue(const float Value)
	{
		AmplitudeDataRange[AmplitudeWriteIndex] = Value;
		AmplitudeWriteIndex = AmplitudeDataRange.GetNextIndex(AmplitudeWriteIndex);

		constexpr float SilentAmplitudeThreshold = UE_KINDA_SMALL_NUMBER;
		if (FMath::IsNearlyZero(Value, SilentAmplitudeThreshold))
		{
			NumConsecutiveSilentAmplitudeValues = FMath::Min(NumConsecutiveSilentAmplitudeValues + 1u, FSignalFlowDashboardEntryPrivate::DataPointsCapacity);
		}
		else
		{
			NumConsecutiveSilentAmplitudeValues = 0u;
		}
	}

	void FSignalFlowDashboardEntry::ResetDataBuffers()
	{
		for (uint32 Index = 0u; Index < AmplitudeDataRange.Capacity(); ++Index)
		{
			AmplitudeDataRange[Index] = 0.0f;
		}

		AmplitudeWriteIndex = 0;
		NumConsecutiveSilentAmplitudeValues = FSignalFlowDashboardEntryPrivate::DataPointsCapacity;
	}

	bool FSignalFlowDashboardEntry::IsEntryAmplitudeWindowSilent() const
	{
		return NumConsecutiveSilentAmplitudeValues == FSignalFlowDashboardEntryPrivate::DataPointsCapacity;
	}
} // namespace
