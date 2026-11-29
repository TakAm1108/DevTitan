
#pragma once

#include "Math/NumericLimits.h"
#include "Trace/Analyzer.h"

#include "AtomInsightsDataSource.h"
#include "AtomInsightsTypes.h"
#include "Cache/IAtomCachedMessage.h"
#include "Messages/AnalyzerMessageQueue.h"

#if !WITH_EDITOR
#include "Common/PagedArray.h"
#include "TraceServices/Model/AnalysisSession.h"
#endif // !WITH_EDITOR

namespace Atom::Insights
{
	namespace SoundSpatializationMessageNames
	{
		extern const FName Update;
		extern const FName DistanceAttenuation;
		extern const FName Volume;
		extern const FName Envelope;
		extern const FName Stop;
		extern const FName Virtualize;
		extern const FName Realize;
		extern const FName Ping;
		extern const FName ListenerTransform;
	};

	struct FSoundSpatializationMessageBase : public IAtomCachedMessage
	{
		FSoundSpatializationMessageBase() = default;
		FSoundSpatializationMessageBase(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint64 GetID() const override { return PlayOrder; }

		FAtomRuntimeId RuntimeID = INDEX_NONE;
		uint32 PlayOrder = INDEX_NONE;
		uint32 ActiveSoundPlayOrder = INDEX_NONE;
	};

	struct FSoundSpatializationUpdateMessage : public FSoundSpatializationMessageBase
	{
		FSoundSpatializationUpdateMessage() = default;
		FSoundSpatializationUpdateMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual const FName GetMessageName() const override { return SoundSpatializationMessageNames::Update; }
		virtual uint32 GetSizeOf() const override { return sizeof(FSoundSpatializationUpdateMessage); }

		double LocationX = 0.0;
		double LocationY = 0.0;
		double LocationZ = 0.0;

		double RotatorPitch = 0.0;
		double RotatorYaw = 0.0;
		double RotatorRoll = 0.0;
	};

	struct FSoundSpatializationDistanceAttenuationMessage : public FSoundSpatializationMessageBase
	{
		FSoundSpatializationDistanceAttenuationMessage() = default;
		FSoundSpatializationDistanceAttenuationMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual const FName GetMessageName() const override { return SoundSpatializationMessageNames::DistanceAttenuation; }
		virtual uint32 GetSizeOf() const override { return sizeof(FSoundSpatializationDistanceAttenuationMessage); }

		float DistanceAttenuation = 1.0f;
	};

	struct FSoundSpatializationVolumeMessage : public FSoundSpatializationMessageBase
	{
		FSoundSpatializationVolumeMessage() = default;
		FSoundSpatializationVolumeMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual const FName GetMessageName() const override { return SoundSpatializationMessageNames::Volume; }
		virtual uint32 GetSizeOf() const override { return sizeof(FSoundSpatializationVolumeMessage); }

		float Volume = 0.0f;
	};

	struct FSoundSpatializationEnvelopeMessage : public FSoundSpatializationMessageBase
	{
		FSoundSpatializationEnvelopeMessage() = default;
		FSoundSpatializationEnvelopeMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual const FName GetMessageName() const override { return SoundSpatializationMessageNames::Envelope; }
		virtual uint32 GetSizeOf() const override { return sizeof(FSoundSpatializationEnvelopeMessage); }

		float Envelope = 0.0f;
	};

	/** Base for messages keyed by the ActiveSound's own PlayOrder rather than a per-instance PlayOrder (Stop/Virtualize/Realize/Ping). */
	struct FSoundSpatializationActiveSoundMessageBase : public IAtomCachedMessage
	{
		FSoundSpatializationActiveSoundMessageBase() = default;
		FSoundSpatializationActiveSoundMessageBase(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint64 GetID() const override { return ActiveSoundPlayOrder; }

		FAtomRuntimeId RuntimeID = INDEX_NONE;
		uint32 ActiveSoundPlayOrder = INDEX_NONE;
	};

	struct FSoundSpatializationStopMessage : public FSoundSpatializationActiveSoundMessageBase
	{
		FSoundSpatializationStopMessage() = default;
		FSoundSpatializationStopMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
			: FSoundSpatializationActiveSoundMessageBase(InContext)
		{
		}

		virtual const FName GetMessageName() const override { return SoundSpatializationMessageNames::Stop; }
		virtual uint32 GetSizeOf() const override { return sizeof(FSoundSpatializationStopMessage); }
	};

	struct FSoundSpatializationVirtualizeMessage : public FSoundSpatializationActiveSoundMessageBase
	{
		FSoundSpatializationVirtualizeMessage() = default;
		FSoundSpatializationVirtualizeMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
			: FSoundSpatializationActiveSoundMessageBase(InContext)
		{
		}

		virtual const FName GetMessageName() const override { return SoundSpatializationMessageNames::Virtualize; }
		virtual uint32 GetSizeOf() const override { return sizeof(FSoundSpatializationVirtualizeMessage); }
	};

	struct FSoundSpatializationRealizeMessage : public FSoundSpatializationActiveSoundMessageBase
	{
		FSoundSpatializationRealizeMessage() = default;
		FSoundSpatializationRealizeMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
			: FSoundSpatializationActiveSoundMessageBase(InContext)
		{
		}

		virtual const FName GetMessageName() const override { return SoundSpatializationMessageNames::Realize; }
		virtual uint32 GetSizeOf() const override { return sizeof(FSoundSpatializationRealizeMessage); }
	};

	/** Periodic "still alive" heartbeat (SoundIsAlivePing) carrying the sound's name; unlike a one-shot start event, it keeps re-arriving so late-joining Insights sessions still pick up the name. */
	struct FSoundSpatializationPingMessage : public FSoundSpatializationActiveSoundMessageBase
	{
		FSoundSpatializationPingMessage() = default;
		FSoundSpatializationPingMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual const FName GetMessageName() const override { return SoundSpatializationMessageNames::Ping; }
		virtual uint32 GetSizeOf() const override;

		/** Short asset name (not the full path) of the sound. */
		FName Name;
	};

	/** Listener transform, traced once per listener per runtime tick (not tied to any PlayOrder). */
	struct FSoundSpatializationListenerTransformMessage : public IAtomCachedMessage
	{
		FSoundSpatializationListenerTransformMessage() = default;
		FSoundSpatializationListenerTransformMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint64 GetID() const override { return ListenerIndex; }
		virtual const FName GetMessageName() const override { return SoundSpatializationMessageNames::ListenerTransform; }
		virtual uint32 GetSizeOf() const override { return sizeof(FSoundSpatializationListenerTransformMessage); }

		FAtomRuntimeId RuntimeID = INDEX_NONE;
		int32 ListenerIndex = INDEX_NONE;

		double LocationX = 0.0;
		double LocationY = 0.0;
		double LocationZ = 0.0;

		double RotatorPitch = 0.0;
		double RotatorYaw = 0.0;
		double RotatorRoll = 0.0;
	};

	class FSoundSpatializationDashboardEntry : public IDashboardDataViewEntry
	{
	public:
		FSoundSpatializationDashboardEntry() = default;
		virtual ~FSoundSpatializationDashboardEntry() = default;

		virtual bool IsValid() const override
		{
			return PlayOrder != static_cast<uint32>(INDEX_NONE);
		}

		FAtomRuntimeId RuntimeID = INDEX_NONE;
		uint32 PlayOrder = static_cast<uint32>(INDEX_NONE);
		uint32 ActiveSoundPlayOrder = static_cast<uint32>(INDEX_NONE);

		double Timestamp = 0.0;

		FVector Location = FVector::ZeroVector;
		FRotator Rotator = FRotator::ZeroRotator;

		float DistanceAttenuation = 1.0f;
		float Volume = 0.0f;
		float EnvelopeValue = 0.0f;
		bool bVirtualized = false;
		FName Name;
	};

	class FSoundSpatializationMessages
	{
		TAnalyzerMessageQueue<FSoundSpatializationUpdateMessage> UpdateMessages;
		TAnalyzerMessageQueue<FSoundSpatializationDistanceAttenuationMessage> DistanceAttenuationMessages;
		TAnalyzerMessageQueue<FSoundSpatializationVolumeMessage> VolumeMessages;
		TAnalyzerMessageQueue<FSoundSpatializationEnvelopeMessage> EnvelopeMessages;
		TAnalyzerMessageQueue<FSoundSpatializationStopMessage> StopMessages;
		TAnalyzerMessageQueue<FSoundSpatializationVirtualizeMessage> VirtualizeMessages;
		TAnalyzerMessageQueue<FSoundSpatializationRealizeMessage> RealizeMessages;
		TAnalyzerMessageQueue<FSoundSpatializationPingMessage> PingMessages;
		TAnalyzerMessageQueue<FSoundSpatializationListenerTransformMessage> ListenerTransformMessages;

		friend class FSoundSpatializationTraceProvider;
	};

} // namespace
