
#pragma once

#include "Cache/IAtomCachedMessage.h"
#include "Containers/CircularBuffer.h"
#include "Messages/AnalyzerMessageQueue.h"
#include "Messages/AtomSignalFlowEntryKey.h"
#include "Messages/AudioBusTraceMessages.h"
#include "Messages/SoundTraceMessages.h"
#include "Messages/SubmixTraceMessages.h"
#include "Trace/Analyzer.h"
#include "Views/TableDashboardViewFactory.h"

namespace Atom::Insights
{
	namespace SignalFlowMessageNames
	{
		extern const FName SoundToBusSend;
		extern const FName SoundToAudioBusSend;
		extern const FName SubmixToSubmixSend;
	};

	struct FSignalFlowSendMessageBase : public IAtomCachedMessage
	{
		FSignalFlowSendMessageBase() = default;
		FSignalFlowSendMessageBase(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override;

		struct FSendInfoPair
		{
			uint32 ReceiverID = INDEX_NONE;
			float SendLevel = 0.0f;
		};

		FAtomRuntimeId RuntimeID = INDEX_NONE;
		uint32 SenderID = INDEX_NONE;
		TArray<FSendInfoPair> SendInfos;
	};

	// A sound's send(s) to one or more channel-based Buses (UAtomBus, inside a Rack).
	struct FSoundToBusSendMessage : public FSignalFlowSendMessageBase
	{
		FSoundToBusSendMessage() = default;
		FSoundToBusSendMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
			: FSignalFlowSendMessageBase(InContext)
		{
		}

		virtual uint64 GetID() const override { return GetTypeHash(FSignalFlowEntryKey{ RuntimeID, ESignalFlowEntryType::SoundSource, SenderID }); }
		virtual const FName GetMessageName() const override { return SignalFlowMessageNames::SoundToBusSend; }
	};

	// A sound's send(s) to one or more patch UAtomAudioBus.
	struct FSoundToAudioBusSendMessage : public FSignalFlowSendMessageBase
	{
		FSoundToAudioBusSendMessage() = default;
		FSoundToAudioBusSendMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
			: FSignalFlowSendMessageBase(InContext)
		{
		}

		virtual uint64 GetID() const override { return GetTypeHash(FSignalFlowEntryKey{ RuntimeID, ESignalFlowEntryType::SoundSource, SenderID }); }
		virtual const FName GetMessageName() const override { return SignalFlowMessageNames::SoundToAudioBusSend; }
	};

	// A Bus's send to another Bus within its Rack (or another Rack), via UAtomBus::Sends.
	struct FSubmixToSubmixSendMessage : public IAtomCachedMessage
	{
		FSubmixToSubmixSendMessage() = default;
		FSubmixToSubmixSendMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override { return sizeof(FSubmixToSubmixSendMessage); }
		virtual uint64 GetID() const override { return GetTypeHash(FSignalFlowEntryKey{ RuntimeID, ESignalFlowEntryType::Bus, SenderID }); }
		virtual const FName GetMessageName() const override { return SignalFlowMessageNames::SubmixToSubmixSend; }

		FAtomRuntimeId RuntimeID = INDEX_NONE;
		uint32 SenderID = INDEX_NONE;
		uint32 ReceiverID = INDEX_NONE;
		float SendLevel = 0.0f;

#if WITH_EDITORONLY_DATA
		uint8 SendType = 0;
#endif // WITH_EDITORONLY_DATA
	};

	class FSignalFlowMessages
	{
		TAnalyzerMessageQueue<FSoundStartMessage> SoundStartMessages;
		TAnalyzerMessageQueue<FSoundIsAlivePingMessage> SoundIsAlivePingMessages;
		TAnalyzerMessageQueue<FSoundPlaybackStartMessage> SoundPlaybackStartMessages;
		TAnalyzerMessageQueue<FSoundPlaybackIsAlivePingMessage> SoundPlaybackIsAlivePingMessages;
		TAnalyzerMessageQueue<FSoundPlaybackStopMessage> SoundPlaybackStopMessages;
		TAnalyzerMessageQueue<FSoundStopMessage> SoundStopMessages;

		TAnalyzerMessageQueue<FAudioBusStartMessage> BusStartMessages;
		TAnalyzerMessageQueue<FAudioBusHasActivityMessage> BusIsAlivePingMessages;
		TAnalyzerMessageQueue<FAudioBusStopMessage> BusStopMessages;

		TAnalyzerMessageQueue<FSubmixLoadedMessage> SubmixLoadedMessages;
		TAnalyzerMessageQueue<FSubmixAlivePingMessage> SubmixAliveMessages;
		TAnalyzerMessageQueue<FSubmixUnloadedMessage> SubmixUnloadedMessages;

		TAnalyzerMessageQueue<FSoundToBusSendMessage> SoundToBusSendMessages;
		TAnalyzerMessageQueue<FSoundToAudioBusSendMessage> SoundToAudioBusSendMessages;
		TAnalyzerMessageQueue<FSubmixToSubmixSendMessage> SubmixToSubmixSendMessages;

		TAnalyzerMessageQueue<FSoundEnvelopeMessage> SoundEnvelopeMessages;
		TAnalyzerMessageQueue<FSoundVolumeMessage> SoundVolumeMessages;
		TAnalyzerMessageQueue<FSoundPitchMessage> SoundPitchMessages;
		TAnalyzerMessageQueue<FSoundLPFFreqMessage> SoundLPFFreqMessages;
		TAnalyzerMessageQueue<FSoundHPFFreqMessage> SoundHPFFreqMessages;
		TAnalyzerMessageQueue<FSoundPriorityMessage> SoundPriorityMessages;
		TAnalyzerMessageQueue<FSoundDistanceMessage> SoundDistanceMessages;
		TAnalyzerMessageQueue<FSoundDistanceAttenuationMessage> SoundAttenuationMessages;
		TAnalyzerMessageQueue<FSoundRelativeRenderCostMessage> SoundRelativeRenderCostMessages;

		friend class FAtomSignalFlowTraceProvider;
	};

	struct FSignalFlowOutputData
	{
		TOptional<float> SendLevel;

#if WITH_EDITORONLY_DATA
		TOptional<uint8> SendType; // EAtomBusSendType - only set for Bus->Bus connections
#endif // WITH_EDITORONLY_DATA
	};

	struct FSignalFlowDashboardEntry : public IObjectDashboardEntry
	{
		FSignalFlowDashboardEntry();
		virtual ~FSignalFlowDashboardEntry() = default;

		virtual FText GetDisplayName() const override
		{
			// Name is a full object path. For top-level assets (e.g. AudioBus) this is "Pkg.AssetName".
			// For subobjects (e.g. a Bus nested inside its owning Rack) it's "Pkg.RackName:BusName" - show
			// it as "RackName.BusName" so buses with the same name in different racks (e.g. every rack's
			// "MasterOutBus") stay distinguishable, instead of just "RackName" (GetAssetName() alone) or
			// just "BusName" (the subpath alone).
			const FSoftObjectPath ObjectPath(Name);
			const FString AssetName = ObjectPath.GetAssetName();
			const FString SubPath(ObjectPath.GetSubPathUtf8String());

			FString DisplayName = SubPath.IsEmpty() ? AssetName : (AssetName + TEXT(":") + SubPath);

			return DisplayName.IsEmpty() ? FText::FromString(Name) : FText::FromString(DisplayName);
		}

		virtual FString GetObjectPath() const { return Name; }
		virtual const UObject* GetObject() const override { return FSoftObjectPath(Name).ResolveObject(); }
		virtual UObject* GetObject() override { return FSoftObjectPath(Name).ResolveObject(); }
		virtual bool IsValid() const override { return SignalFlowNodeID != static_cast<uint32>(INDEX_NONE); }

		FSignalFlowEntryKey GetSignalFlowEntryKey() const { return { RuntimeID, EntryType, SignalFlowNodeID }; }

		void WriteNewAmplitudeValue(const float Value);
		void ResetDataBuffers();
		bool IsEntryAmplitudeWindowSilent() const;

		FAtomRuntimeId RuntimeID = INDEX_NONE;
		ESignalFlowEntryType EntryType = ESignalFlowEntryType::SoundSource;
		uint32 SignalFlowNodeID = INDEX_NONE;
		double Timestamp = 0.0;

		FString Name;
		FName IconName = NAME_None;
		ESoundDashboardEntryType SoundEntryType = ESoundDashboardEntryType::None; // only set for EntryType == SoundSource
		TOptional<FString> AudioComponentName; // only set for EntryType == SoundSource

		TSet<FSignalFlowEntryKey> Inputs;
		TSortedMap<FSignalFlowEntryKey, FSignalFlowOutputData> Outputs;

		TCircularBuffer<float> AmplitudeDataRange;
		int32 AmplitudeWriteIndex = 0;
		uint32 NumConsecutiveSilentAmplitudeValues = 0u;

		TOptional<float> Amplitude;
		TOptional<float> Volume;
		TOptional<float> Pitch;
		TOptional<float> LPFFreq;
		TOptional<float> HPFFreq;
		TOptional<float> Priority;
		TOptional<float> Distance;
		TOptional<float> Attenuation;
		TOptional<float> RelativeRenderCost;
	};
} // namespace
