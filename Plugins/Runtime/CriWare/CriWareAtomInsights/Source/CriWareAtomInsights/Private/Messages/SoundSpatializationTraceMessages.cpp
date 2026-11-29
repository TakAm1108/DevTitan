
#include "Messages/SoundSpatializationTraceMessages.h"

#include "UObject/SoftObjectPath.h"

namespace Atom::Insights
{
	namespace SoundSpatializationMessageNames
	{
		extern const FName Update = "SoundSpatialization";
		extern const FName DistanceAttenuation = "SoundDistanceAttenuation";
		extern const FName Volume = "SoundVolume";
		extern const FName Envelope = "SoundSourceEnvelope";
		extern const FName Stop = "SoundSpatializationStop";
		extern const FName Virtualize = "SoundSpatializationVirtualize";
		extern const FName Realize = "SoundSpatializationRealize";
		extern const FName Ping = "SoundSpatializationPing";
		extern const FName ListenerTransform = "ListenerTransform";
	};

	// FSoundSpatializationMessageBase
	FSoundSpatializationMessageBase::FSoundSpatializationMessageBase(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		RuntimeID = static_cast<FAtomRuntimeId>(EventData.GetValue<uint32>("RuntimeID"));
		Timestamp = InContext.EventTime.AsSeconds(EventData.GetValue<uint64>("Timestamp"));
		PlayOrder = EventData.GetValue<uint32>("PlayOrder");
		ActiveSoundPlayOrder = EventData.GetValue<uint32>("ActiveSoundPlayOrder");
	}

	// FSoundSpatializationUpdateMessage
	FSoundSpatializationUpdateMessage::FSoundSpatializationUpdateMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FSoundSpatializationMessageBase(InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		LocationX = EventData.GetValue<double>("LocationX");
		LocationY = EventData.GetValue<double>("LocationY");
		LocationZ = EventData.GetValue<double>("LocationZ");

		RotatorPitch = EventData.GetValue<double>("RotatorPitch");
		RotatorYaw = EventData.GetValue<double>("RotatorYaw");
		RotatorRoll = EventData.GetValue<double>("RotatorRoll");
	}

	// FSoundSpatializationDistanceAttenuationMessage
	FSoundSpatializationDistanceAttenuationMessage::FSoundSpatializationDistanceAttenuationMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FSoundSpatializationMessageBase(InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		DistanceAttenuation = EventData.GetValue<float>("DistanceAttenuation");
	}

	// FSoundSpatializationVolumeMessage
	FSoundSpatializationVolumeMessage::FSoundSpatializationVolumeMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FSoundSpatializationMessageBase(InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		Volume = EventData.GetValue<float>("Volume");
	}

	// FSoundSpatializationEnvelopeMessage
	FSoundSpatializationEnvelopeMessage::FSoundSpatializationEnvelopeMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FSoundSpatializationMessageBase(InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		Envelope = EventData.GetValue<float>("Envelope");
	}

	// FSoundSpatializationActiveSoundMessageBase
	FSoundSpatializationActiveSoundMessageBase::FSoundSpatializationActiveSoundMessageBase(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		RuntimeID = static_cast<FAtomRuntimeId>(EventData.GetValue<uint32>("RuntimeID"));
		Timestamp = InContext.EventTime.AsSeconds(EventData.GetValue<uint64>("Timestamp"));

		// These events' "PlayOrder" field actually carries the ActiveSound's PlayOrder.
		ActiveSoundPlayOrder = EventData.GetValue<uint32>("PlayOrder");
	}

	// FSoundSpatializationPingMessage
	FSoundSpatializationPingMessage::FSoundSpatializationPingMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FSoundSpatializationActiveSoundMessageBase(InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		FString AssetPathStr;
		EventData.GetString("AssetPath", AssetPathStr);

		const FSoftObjectPath AssetPath(AssetPathStr);
		if (AssetPath.IsValid() && AssetPath.IsSubobject())
		{
			Name = FName(*(AssetPath.GetAssetName() + TEXT(":") + AssetPath.GetSubPathString()));
		}
		else if (AssetPath.IsValid())
		{
			Name = AssetPath.GetAssetFName();
		}
	}

	uint32 FSoundSpatializationPingMessage::GetSizeOf() const
	{
		return sizeof(FSoundSpatializationPingMessage);
	}

	// FSoundSpatializationListenerTransformMessage
	FSoundSpatializationListenerTransformMessage::FSoundSpatializationListenerTransformMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		RuntimeID = static_cast<FAtomRuntimeId>(EventData.GetValue<uint32>("RuntimeID"));
		Timestamp = InContext.EventTime.AsSeconds(EventData.GetValue<uint64>("Timestamp"));
		ListenerIndex = EventData.GetValue<int32>("ListenerIndex");

		LocationX = EventData.GetValue<double>("LocationX");
		LocationY = EventData.GetValue<double>("LocationY");
		LocationZ = EventData.GetValue<double>("LocationZ");

		RotatorPitch = EventData.GetValue<double>("RotatorPitch");
		RotatorYaw = EventData.GetValue<double>("RotatorYaw");
		RotatorRoll = EventData.GetValue<double>("RotatorRoll");
	}
} // namespace
