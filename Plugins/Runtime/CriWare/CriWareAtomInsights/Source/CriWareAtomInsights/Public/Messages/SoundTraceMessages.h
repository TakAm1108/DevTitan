
#pragma once

#include "DSP/Dsp.h"
#include "Messages/AnalyzerMessageQueue.h"
#include "Trace/Analyzer.h"
#include "UObject/SoftObjectPath.h"
#include "Views/TreeDashboardViewFactory.h"

#include "AtomInsightsTypes.h"
#include "Cache/IAtomCachedMessage.h"

#if !WITH_EDITOR
#include "Common/PagedArray.h"
#include "TraceServices/Model/AnalysisSession.h"
#endif // !WITH_EDITOR

namespace Atom::Insights
{
	static constexpr double INVALID_TIMEOUT = -1.0;

	enum class ESoundDashboardEntryType : uint8
	{
		None,
		SoundCue,
		SoundWave,
		ExternalSource,
		ProceduralSource,
		Pinned
	};

	namespace SoundClassNames
	{
		const FString SoundCue = TEXT("AtomSoundCue");
		const FString SoundWave = TEXT("AtomSoundWave");
		const FString ExternalSound = TEXT("AtomExternalSound");
		const FString SoundWaveProcedural = TEXT("AtomSoundWaveProcedural");
	}

	namespace SoundMessageNames
	{
		extern const FName SoundStart;
		extern const FName SoundIsAlivePing;
		extern const FName SoundPlaybackStart;
		extern const FName SoundPlaybackIsAlivePing;
		extern const FName SoundPlaybackStop;
		extern const FName SoundStop;
		
		extern const FName PriorityParam;
		extern const FName DistanceParam;
		extern const FName DistanceAttenuationParam;
		extern const FName HPFFreqParam;
		extern const FName LPFFreqParam;
		extern const FName EnvelopeParam;
		extern const FName PitchParam;
		extern const FName VolumeParam;
		extern const FName RelativeRenderCostParam;
	};

	namespace SoundMessageUtils
	{
		uint64 GeneratePlayOrderUniqueID(const uint32 ActiveSoundPlayOrder, const uint32 PlaybackInstancePlayOrder);
	};

	// Trace messages
	struct FSoundMessageBase : public IAtomCachedMessage
	{
		FSoundMessageBase() = default;
		FSoundMessageBase(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		FAtomRuntimeId RuntimeID = INDEX_NONE;
	};

	struct FSoundParameterMessage : public FSoundMessageBase
	{
		FSoundParameterMessage() = default;

		FSoundParameterMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
			: FSoundMessageBase(InContext)
		{
			PlaybackInstancePlayOrder = InContext.EventData.GetValue<uint32>("PlayOrder");
			ActiveSoundPlayOrder = InContext.EventData.GetValue<uint32>("ActiveSoundPlayOrder");
		}

		virtual uint64 GetID() const override { return SoundMessageUtils::GeneratePlayOrderUniqueID(ActiveSoundPlayOrder, PlaybackInstancePlayOrder); }

		uint32 PlaybackInstancePlayOrder = INDEX_NONE;
		uint32 ActiveSoundPlayOrder = INDEX_NONE;
	};

	struct FSoundStartMessage : public FSoundMessageBase
	{
		FSoundStartMessage() = default;
		FSoundStartMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override;
		virtual const FName GetMessageName() const override { return SoundMessageNames::SoundStart; }
		virtual uint64 GetID() const override { return ActiveSoundPlayOrder; }

		FString Name;
		ESoundDashboardEntryType EntryType;
		FString ActorLabel;
		uint32 ActiveSoundPlayOrder = INDEX_NONE;
	};

	struct FSoundIsAlivePingMessage : public FSoundStartMessage
	{
		FSoundIsAlivePingMessage() = default;
		FSoundIsAlivePingMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
			: FSoundStartMessage(InContext)
		{
		}

		virtual const FName GetMessageName() const override { return SoundMessageNames::SoundIsAlivePing; }
	};

	struct FSoundPlaybackStartMessage : public FSoundStartMessage
	{
		FSoundPlaybackStartMessage() = default;

		FSoundPlaybackStartMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
			: FSoundStartMessage(InContext)
		{
			PlaybackInstancePlayOrder = InContext.EventData.GetValue<uint32>("PlayOrder");
			ActiveSoundPlayOrder = InContext.EventData.GetValue<uint32>("ActiveSoundPlayOrder");
			InContext.EventData.GetString("AudioComponentName", ComponentName);
		}

		virtual uint32 GetSizeOf() const override;
		virtual const FName GetMessageName() const override { return SoundMessageNames::SoundPlaybackStart; }
		virtual uint64 GetID() const override { return SoundMessageUtils::GeneratePlayOrderUniqueID(ActiveSoundPlayOrder, PlaybackInstancePlayOrder); }

		uint32 PlaybackInstancePlayOrder = INDEX_NONE;

		// Name of the owning UAtomComponent, if any - requires the "AudioComponentName" field on the
		// SoundPlaybackStart/SoundPlaybackIsAlivePing trace events (see AtomTraceUtil::GetAtomComponentName).
		FString ComponentName;
	};

	struct FSoundPlaybackIsAlivePingMessage : public FSoundPlaybackStartMessage
	{
		FSoundPlaybackIsAlivePingMessage() = default;
		FSoundPlaybackIsAlivePingMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
			: FSoundPlaybackStartMessage(InContext)
		{
		}

		virtual const FName GetMessageName() const override { return SoundMessageNames::SoundPlaybackIsAlivePing; }
	};

	struct FSoundStopMessage : public FSoundMessageBase
	{
		FSoundStopMessage() = default;
		FSoundStopMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
			: FSoundMessageBase(InContext)
		{
			ActiveSoundPlayOrder = InContext.EventData.GetValue<uint32>("PlayOrder");
		}

		virtual uint32 GetSizeOf() const override;
		virtual const FName GetMessageName() const override { return SoundMessageNames::SoundStop; }
		virtual uint64 GetID() const override { return ActiveSoundPlayOrder; }

		uint32 ActiveSoundPlayOrder = INDEX_NONE;
	};

	// Per-PlaybackInstance stop (distinct from FSoundStopMessage, which is per-ActiveSound).
	struct FSoundPlaybackStopMessage : public FSoundMessageBase
	{
		FSoundPlaybackStopMessage() = default;
		FSoundPlaybackStopMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
			: FSoundMessageBase(InContext)
		{
			PlaybackInstancePlayOrder = InContext.EventData.GetValue<uint32>("PlayOrder");
			ActiveSoundPlayOrder = InContext.EventData.GetValue<uint32>("ActiveSoundPlayOrder");
		}

		virtual uint32 GetSizeOf() const override { return sizeof(FSoundPlaybackStopMessage); }
		virtual const FName GetMessageName() const override { return SoundMessageNames::SoundPlaybackStop; }
		virtual uint64 GetID() const override { return SoundMessageUtils::GeneratePlayOrderUniqueID(ActiveSoundPlayOrder, PlaybackInstancePlayOrder); }

		uint32 PlaybackInstancePlayOrder = INDEX_NONE;
		uint32 ActiveSoundPlayOrder = INDEX_NONE;
	};

#define DEFINE_SOUND_PARAM_MESSAGE(ClassName, MessageName, ParamName, Type, Default)			\
	struct ClassName : public FSoundParameterMessage											\
	{																							\
		ClassName() = default;																	\
		ClassName(const UE::Trace::IAnalyzer::FOnEventContext& InContext)						\
			: FSoundParameterMessage(InContext)													\
		{																						\
			const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;			\
			ParamName = EventData.GetValue<Type>(#ParamName);									\
		}																						\
																								\
		virtual uint32 GetSizeOf() const override { return sizeof(ClassName); }					\
		virtual const FName GetMessageName() const override { return MessageName; }				\
																								\
		Type ParamName = Default;																\
	};

	DEFINE_SOUND_PARAM_MESSAGE(FSoundPriorityMessage, SoundMessageNames::PriorityParam, Priority, float, 0.0f)
	DEFINE_SOUND_PARAM_MESSAGE(FSoundDistanceMessage, SoundMessageNames::DistanceParam, Distance, float, 0.0f)
	DEFINE_SOUND_PARAM_MESSAGE(FSoundDistanceAttenuationMessage, SoundMessageNames::DistanceAttenuationParam, DistanceAttenuation, float, 1.0f)
	DEFINE_SOUND_PARAM_MESSAGE(FSoundHPFFreqMessage, SoundMessageNames::HPFFreqParam, HPFFrequency, float, ATOM_MIN_FILTER_FREQUENCY)
	DEFINE_SOUND_PARAM_MESSAGE(FSoundLPFFreqMessage, SoundMessageNames::LPFFreqParam, LPFFrequency, float, ATOM_MAX_FILTER_FREQUENCY)
	DEFINE_SOUND_PARAM_MESSAGE(FSoundEnvelopeMessage, SoundMessageNames::EnvelopeParam, Envelope, float, 0.0f)
	DEFINE_SOUND_PARAM_MESSAGE(FSoundPitchMessage, SoundMessageNames::PitchParam, Pitch, float, 1.0f)
	DEFINE_SOUND_PARAM_MESSAGE(FSoundVolumeMessage, SoundMessageNames::VolumeParam, Volume, float, 1.0f)
	DEFINE_SOUND_PARAM_MESSAGE(FSoundRelativeRenderCostMessage, SoundMessageNames::RelativeRenderCostParam, RelativeRenderCost, float, 0.0f)
#undef DEFINE_SOUND_PARAM_MESSAGE

	// Trace message queues
	class FSoundMessages
	{
	public:
		TAnalyzerMessageQueue<FSoundStartMessage> ActiveSoundStartMessages;
		TAnalyzerMessageQueue<FSoundPlaybackStartMessage> SoundPlaybackStartMessages;
		TAnalyzerMessageQueue<FSoundIsAlivePingMessage> ActiveSoundIsAlivePingMessages;
		TAnalyzerMessageQueue<FSoundPlaybackIsAlivePingMessage> SoundPlaybackIsAlivePingMessages;
		TAnalyzerMessageQueue<FSoundPriorityMessage> PriorityMessages;
		TAnalyzerMessageQueue<FSoundDistanceMessage> DistanceMessages;
		TAnalyzerMessageQueue<FSoundDistanceAttenuationMessage> DistanceAttenuationMessages;
		TAnalyzerMessageQueue<FSoundHPFFreqMessage> HPFFreqMessages;
		TAnalyzerMessageQueue<FSoundLPFFreqMessage> LPFFreqMessages;
		TAnalyzerMessageQueue<FSoundEnvelopeMessage> AmplitudeMessages;
		TAnalyzerMessageQueue<FSoundVolumeMessage> VolumeMessages;
		TAnalyzerMessageQueue<FSoundPitchMessage> PitchMessages;
		TAnalyzerMessageQueue<FSoundRelativeRenderCostMessage> RelativeRenderCostMessages;
		TAnalyzerMessageQueue<FSoundStopMessage> StopMessages;
		TAnalyzerMessageQueue<FSoundPlaybackStopMessage> PlaybackStopMessages;
	};

	// Dashboard entry
	using FDataPoint = TPair<double, float>; // (Timestamp, Value)

	class FSoundDashboardEntry : public IObjectTreeDashboardEntry
	{
	public:
		FSoundDashboardEntry();
		virtual ~FSoundDashboardEntry() = default;

		virtual TObjectPtr<UObject> GetObject() override { return FSoftObjectPath(FullName).ResolveObject(); }
		virtual const TObjectPtr<UObject> GetObject() const override { return FSoftObjectPath(FullName).ResolveObject(); }

		void SetName(const FString& InName)
		{
			FullName = InName;

			const FSoftObjectPath AssetPath(InName);

			if (AssetPath.IsValid())
			{
				if (AssetPath.IsSubobject())
				{
					DisplayNameStr	= AssetPath.GetAssetName() + TEXT(":") + AssetPath.GetSubPathString();
					DisplayName		= FName(DisplayNameStr);
					DisplayNameText = FText::FromString(DisplayNameStr);
				}
				else
				{
					DisplayNameStr = AssetPath.GetAssetName();
					DisplayName = AssetPath.GetAssetFName();
					DisplayNameText = FText::FromString(DisplayNameStr);
				}
			}
			else
			{
				DisplayNameStr  = InName;
				DisplayName     = FName(InName);
				DisplayNameText = FText::FromString(InName);
			}
		}

		virtual const FText& GetDisplayName() const override
		{
			return DisplayNameText;
		}

		const FName& GetDisplayFName() const
		{
			return DisplayName;
		}

		const FString& GetDisplayNameStr() const
		{
			return DisplayNameStr;
		}

		virtual const FLinearColor& GetEntryColor() const override
		{
			return bIsCategory ? FLinearColor::White : EntryColor;
		}

		virtual void SetEntryColor(const FLinearColor& Color) override
		{
			EntryColor = Color;
		}

		virtual bool IsValid() const override { return ActiveSoundPlayOrder != INDEX_NONE; }
		virtual uint64 GetEntryID() const override { return SoundMessageUtils::GeneratePlayOrderUniqueID(ActiveSoundPlayOrder, PlaybackInstancePlayOrder); }

		virtual bool HasSetInitExpansion() const override { return bHasSetInitExpansion; }
		virtual void ResetHasSetInitExpansion() override { bHasSetInitExpansion = true; }

		void ResetDataBuffers(const uint32 DataPointsCapacity);

		enum class EPinnedEntryType : uint8
		{
			None = 0,
			PinnedCopy,
			HiddenOriginalEntry
		};

		FAtomRuntimeId RuntimeID = INDEX_NONE;
		uint32 PlaybackInstancePlayOrder = INDEX_NONE;
		uint32 ActiveSoundPlayOrder = INDEX_NONE;
		double Timestamp = 0.0;
		double TimeoutTimestamp = INVALID_TIMEOUT;
		FText CategoryName;
		FLinearColor EntryColor = FColor::MakeRandomColor();
		ESoundDashboardEntryType EntryType = ESoundDashboardEntryType::None;
		EPinnedEntryType PinnedEntryType = EPinnedEntryType::None;
		bool bIsCategory = false;
		bool bHasSetInitExpansion = false;
		bool bIsVisible = false;
		bool bIsPlotActive = false;
		bool bForceKeepEntryAlive = false;

		::Audio::TCircularAudioBuffer<FDataPoint> PriorityDataRange;
		::Audio::TCircularAudioBuffer<FDataPoint> DistanceDataRange;
		::Audio::TCircularAudioBuffer<FDataPoint> DistanceAttenuationDataRange;
		::Audio::TCircularAudioBuffer<FDataPoint> LPFFreqDataRange;
		::Audio::TCircularAudioBuffer<FDataPoint> HPFFreqDataRange;
		::Audio::TCircularAudioBuffer<FDataPoint> AmplitudeDataRange;
		::Audio::TCircularAudioBuffer<FDataPoint> VolumeDataRange;
		::Audio::TCircularAudioBuffer<FDataPoint> PitchDataRange;
		::Audio::TCircularAudioBuffer<FDataPoint> RelativeRenderCostDataRange;

		float PriorityDataPoint = 0.0f;
		float DistanceDataPoint = 0.0f;
		float DistanceAttenuationDataPoint = 0.0f;
		float LPFFreqDataPoint = 20000.0f;
		float HPFFreqDataPoint = 0.0f;
		float AmplitudeDataPoint = ATOM_MIN_VOLUME_DECIBELS;
		float VolumeDataPoint = 0.0f;
		float PitchDataPoint = 1.0f;
		float RelativeRenderCostDataPoint = 0.0f;

		FText ActorLabel;

	private:
		FString FullName;
		FName DisplayName;
		FString DisplayNameStr;
		FText DisplayNameText;
	};
} // namespace
