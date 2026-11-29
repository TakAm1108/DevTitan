
#pragma once

#include "Trace/Analyzer.h"

#include "Cache/IAtomCachedMessage.h"
#include "Providers/AudioMeterProvider.h"
#include "Messages/AnalyzerMessageQueue.h"
#include "Views/TableDashboardViewFactory.h"

#if !WITH_EDITOR
#include "Common/PagedArray.h"
#include "TraceServices/Model/AnalysisSession.h"
#endif // !WITH_EDITOR

namespace Atom::Insights
{
	namespace SubmixMessageNames
	{
		extern const FName Loaded;
		extern const FName IsAlivePing;
		extern const FName HasActivity;
		extern const FName LevelMeterEnabled;
		extern const FName LevelMeterValues;
		extern const FName LoudnessValues;
		extern const FName TruePeakValue;
		extern const FName Unloaded;
	};

	struct FSubmixMessageBase : public IAtomCachedMessage
	{
		FSubmixMessageBase() = default;
		FSubmixMessageBase(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint64 GetID() const override { return SubmixID; };
		virtual uint32 GetSizeOf() const override { return sizeof(FSubmixMessageBase); };

		FAtomRuntimeId RuntimeID = INDEX_NONE;
		uint32 SubmixID = INDEX_NONE;
	};

	struct FSubmixLoadedMessage : public FSubmixMessageBase
	{
		FSubmixLoadedMessage() = default;
		FSubmixLoadedMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override;
		virtual const FName GetMessageName() const override { return SubmixMessageNames::Loaded; }

		FString Name;
		int32 NumChannels = 0;
		bool bIsMainSubmix = false;
	};

	struct FSubmixAlivePingMessage : public FSubmixMessageBase
	{
		FSubmixAlivePingMessage() = default;
		FSubmixAlivePingMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override;
		virtual const FName GetMessageName() const override { return SubmixMessageNames::IsAlivePing; }

		FString Name;
		int32 NumChannels = 0;
		bool bIsMainSubmix = false;
		bool bIsObjectBased = false;
	};

	struct FSubmixHasActivityMessage : public FSubmixMessageBase
	{
		FSubmixHasActivityMessage() = default;
		FSubmixHasActivityMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override { return sizeof(FSubmixHasActivityMessage); };
		virtual const FName GetMessageName() const override { return SubmixMessageNames::HasActivity; }

		bool bHasActivity = false;
	};

	struct FSubmixLevelMeterEnabledMessage : public FSubmixMessageBase
	{
		FSubmixLevelMeterEnabledMessage() = default;
		FSubmixLevelMeterEnabledMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override { return sizeof(FSubmixLevelMeterEnabledMessage); };
		virtual const FName GetMessageName() const override { return SubmixMessageNames::LevelMeterEnabled; }

		bool bLevelMeterEnabled = false;
	};

	struct FSubmixLevelMeterValuesMessage : public FSubmixMessageBase
	{
		FSubmixLevelMeterValuesMessage() = default;
		FSubmixLevelMeterValuesMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override;
		virtual const FName GetMessageName() const override { return SubmixMessageNames::LevelMeterValues; }

		TArray<float> PeakValues;
		TArray<float> PeakHoldValues;
	};

	struct FSubmixLoudnessValuesMessage : public FSubmixMessageBase
	{
		FSubmixLoudnessValuesMessage() = default;
		FSubmixLoudnessValuesMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override { return sizeof(FSubmixLoudnessValuesMessage); };
		virtual const FName GetMessageName() const override { return SubmixMessageNames::LoudnessValues; }

		float Momentary = 0.0f;
		float ShortTerm = 0.0f;
		float Integrated = 0.0f;
	};

	struct FSubmixTruePeakValueMessage : public FSubmixMessageBase
	{
		FSubmixTruePeakValueMessage() = default;
		FSubmixTruePeakValueMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override { return sizeof(FSubmixTruePeakValueMessage); };
		virtual const FName GetMessageName() const override { return SubmixMessageNames::TruePeakValue; }

		float TruePeakMaxValueDb = 0.0f;
	};

	struct FSubmixUnloadedMessage : public FSubmixMessageBase
	{
		FSubmixUnloadedMessage() = default;
		FSubmixUnloadedMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext);

		virtual uint32 GetSizeOf() const override { return sizeof(FSubmixUnloadedMessage); };
		virtual const FName GetMessageName() const override { return SubmixMessageNames::Unloaded; }

	};

	class FSubmixMessages
	{
		TAnalyzerMessageQueue<FSubmixLoadedMessage> LoadedMessages;
		TAnalyzerMessageQueue<FSubmixAlivePingMessage> AlivePingMessages;
		TAnalyzerMessageQueue<FSubmixHasActivityMessage> HasActivityMessages;
		TAnalyzerMessageQueue<FSubmixLevelMeterEnabledMessage> LevelMeterEnabledMessages;
		TAnalyzerMessageQueue<FSubmixLevelMeterValuesMessage> LevelMeterValuesMessages;
		TAnalyzerMessageQueue<FSubmixLoudnessValuesMessage> LoudnessValuesMessages;
		TAnalyzerMessageQueue<FSubmixTruePeakValueMessage> TruePeakValueMessages;
		TAnalyzerMessageQueue<FSubmixUnloadedMessage> UnloadedMessages;

		friend class FSubmixTraceProvider;
	};

	struct FSubmixDashboardEntry : public IObjectDashboardEntry
	{
		FSubmixDashboardEntry();
		FSubmixDashboardEntry(FSubmixDashboardEntry& Other); // Copy constructor - make sure we take a deep copy of FAudioMeterInfo

		virtual ~FSubmixDashboardEntry() = default;

		FSubmixDashboardEntry& operator=(const FSubmixDashboardEntry& Other);

		virtual FText GetDisplayName() const override 
		{
			if (FSoftObjectPath(Name).IsSubobject())
			{
				return FText::FromString(FSoftObjectPath(Name).GetAssetName() + TEXT(":") + FSoftObjectPath(Name).GetSubPathString());
			}
			return FText::FromString(FSoftObjectPath(Name).GetAssetName());
		}
		virtual const UObject* GetObject() const override { return FSoftObjectPath(Name).ResolveObject(); }
		virtual UObject* GetObject() override { return FSoftObjectPath(Name).ResolveObject(); }
		virtual bool IsValid() const override { return SubmixID != static_cast<uint32>(INDEX_NONE); }

		bool IsMainSubmix() const { return bIsMainSubmix; }
		bool IsObjectBased() const { return bIsObjectBased; }

		uint32 SubmixID = INDEX_NONE;
		double Timestamp = 0.0;

		TSharedRef<FAudioMeterInfo> AudioMeterInfo;

		FString Name;
		bool bHasActivity = false;
		bool bLevelMeterEnabled = false;
		bool bIsMainSubmix = false;
		bool bIsObjectBased = false;

		float MomentaryLoudness = 0.0f;
		float ShortTermLoudness = 0.0f;
		float IntegratedLoudness = 0.0f;
		float TruePeakMaxValueDb = 0.0f;
	};
} // namespace
