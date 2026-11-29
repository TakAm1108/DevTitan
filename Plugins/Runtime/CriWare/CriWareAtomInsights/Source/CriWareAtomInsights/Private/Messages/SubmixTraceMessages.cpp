
#include "Messages/SubmixTraceMessages.h"

namespace Atom::Insights
{
	namespace SubmixMessageNames
	{
		const FName Loaded = "SubmixLoaded";
		const FName IsAlivePing = "SubmixAlivePing";
		const FName HasActivity = "SubmixHasActivity";
		const FName LevelMeterEnabled = "SubmixLevelMeterEnabled";
		const FName LevelMeterValues = "SubmixLevelMeterValues";
		const FName LoudnessValues = "SubmixLoudnessValues";
		const FName TruePeakValue = "SubmixTruePeakValue";
		const FName Unloaded = "SubmixUnloaded";
	}

	// FSubmixMessageBase
	FSubmixMessageBase::FSubmixMessageBase(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		RuntimeID = static_cast<FAtomRuntimeId>(EventData.GetValue<uint32>("RuntimeID"));
		SubmixID = EventData.GetValue<uint32>("SubmixID");
		Timestamp = InContext.EventTime.AsSeconds(EventData.GetValue<uint64>("Timestamp"));
	}

	// FSubmixLoadedMessage
	FSubmixLoadedMessage::FSubmixLoadedMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FSubmixMessageBase(InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		EventData.GetString("Name", Name);
		NumChannels = EventData.GetValue<int32>("NumChannels");
		bIsMainSubmix = EventData.GetValue<bool>("IsMainSubmix");
	}

	uint32 FSubmixLoadedMessage::GetSizeOf() const
	{
		// Start with the fixed size of the struct
		uint32 MemorySize = sizeof(FSubmixLoadedMessage);

		// Add any dynamically sized members
		MemorySize += Name.GetAllocatedSize();

		return MemorySize;
	};

	// FSubmixAlivePingMessage
	FSubmixAlivePingMessage::FSubmixAlivePingMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FSubmixMessageBase(InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		EventData.GetString("Name", Name);
		NumChannels = EventData.GetValue<int32>("NumChannels");
		bIsMainSubmix = EventData.GetValue<bool>("IsMainSubmix");
		bIsObjectBased = EventData.GetValue<bool>("IsObjectBased");
	}

	uint32 FSubmixAlivePingMessage::GetSizeOf() const
	{
		// Start with the fixed size of the struct
		uint32 MemorySize = sizeof(FSubmixAlivePingMessage);

		// Add any dynamically sized members
		MemorySize += Name.GetAllocatedSize();

		return MemorySize;
	};

	// FSubmixHasActivityMessage
	FSubmixHasActivityMessage::FSubmixHasActivityMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FSubmixMessageBase(InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		bHasActivity = EventData.GetValue<bool>("HasActivity");
	}

	// FSubmixLevelMeterEnabledMessage
	FSubmixLevelMeterEnabledMessage::FSubmixLevelMeterEnabledMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FSubmixMessageBase(InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		bLevelMeterEnabled = EventData.GetValue<bool>("LevelMeterEnabled");
	}

	// FSubmixLevelMeterValuesMessage
	FSubmixLevelMeterValuesMessage::FSubmixLevelMeterValuesMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FSubmixMessageBase(InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		const TArrayView<const float> PeakValuesView = EventData.GetArrayView<float>("PeakValues");
		for (const auto& PeakValue : PeakValuesView)
		{
			PeakValues.Emplace(PeakValue);
		}

		const TArrayView<const float> PeakHoldValuesView = EventData.GetArrayView<float>("PeakHoldValues");
		for (const auto& PeakHoldValue : PeakHoldValuesView)
		{
			PeakHoldValues.Emplace(PeakHoldValue);
		}
	}

	uint32 FSubmixLevelMeterValuesMessage::GetSizeOf() const
	{
		// Start with the fixed size of the struct
		uint32 MemorySize = sizeof(FSubmixLevelMeterValuesMessage);

		// Add any dynamically sized members
		MemorySize += PeakValues.Num() * sizeof(PeakValues[0]);
		MemorySize += PeakHoldValues.Num() * sizeof(PeakHoldValues[0]);

		return MemorySize;
	};

	// FSubmixLoudnessValuesMessage
	FSubmixLoudnessValuesMessage::FSubmixLoudnessValuesMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FSubmixMessageBase(InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		Momentary = EventData.GetValue<float>("Momentary");
		ShortTerm = EventData.GetValue<float>("ShortTerm");
		Integrated = EventData.GetValue<float>("Integrated");
	}

	// FSubmixTruePeakValueMessage
	FSubmixTruePeakValueMessage::FSubmixTruePeakValueMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FSubmixMessageBase(InContext)
	{
		const UE::Trace::IAnalyzer::FEventData& EventData = InContext.EventData;

		TruePeakMaxValueDb = EventData.GetValue<float>("TruePeakMaxValueDb");
	}

	// FSubmixUnloadedMessage
	FSubmixUnloadedMessage::FSubmixUnloadedMessage(const UE::Trace::IAnalyzer::FOnEventContext& InContext)
		: FSubmixMessageBase(InContext)
	{

	};

	// FSubmixDashboardEntry
	FSubmixDashboardEntry::FSubmixDashboardEntry()
		: AudioMeterInfo(MakeShared<FAudioMeterInfo>())
	{
	}

	FSubmixDashboardEntry::FSubmixDashboardEntry(FSubmixDashboardEntry& Other)
		: SubmixID(Other.SubmixID)
		, Timestamp(Other.Timestamp)
		, AudioMeterInfo(MakeShared<FAudioMeterInfo>(*Other.AudioMeterInfo))
		, Name(Other.Name)
		, bHasActivity(Other.bHasActivity)
		, bLevelMeterEnabled(Other.bLevelMeterEnabled)
		, bIsMainSubmix(Other.bIsMainSubmix)
		, bIsObjectBased(Other.bIsObjectBased)
		, MomentaryLoudness(Other.MomentaryLoudness)
		, ShortTermLoudness(Other.ShortTermLoudness)
		, IntegratedLoudness(Other.IntegratedLoudness)
		, TruePeakMaxValueDb(Other.TruePeakMaxValueDb)
	{
	}

	FSubmixDashboardEntry& FSubmixDashboardEntry::operator=(const FSubmixDashboardEntry& Other)
	{
		if (this == &Other)
		{
			return *this;
		}

		SubmixID = Other.SubmixID;
		Timestamp = Other.Timestamp;
		AudioMeterInfo = MakeShared<FAudioMeterInfo>(*Other.AudioMeterInfo);
		Name = Other.Name;
		bHasActivity = Other.bHasActivity;
		bLevelMeterEnabled = Other.bLevelMeterEnabled;
		bIsMainSubmix = Other.bIsMainSubmix;
		bIsObjectBased = Other.bIsObjectBased;
		MomentaryLoudness = Other.MomentaryLoudness;
		ShortTermLoudness = Other.ShortTermLoudness;
		IntegratedLoudness = Other.IntegratedLoudness;
		TruePeakMaxValueDb = Other.TruePeakMaxValueDb;

		return *this;
	}
} // namespace
