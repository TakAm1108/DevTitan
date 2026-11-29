
#pragma once

#include "CoreTypes.h"
#include "HAL/Platform.h"
#include "Templates/TypeHash.h"

#include "ICriWareAtomInsightsModule.h"

namespace Atom::Insights
{
	// Which render stage does this node belong to.
	// This enum is in the order the render stages occur - from root to Atom runtime
	enum class ESignalFlowEntryType : int32
	{
		OwnerObject = 0,
		SoundSource,
		AudioBus,
		Bus,
		AtomRuntime,

		///
		InvalidLow = TNumericLimits<int32>::Lowest(),
		InvalidMax = TNumericLimits<int32>::Max()
	};

	enum class ESignalFlowNodeDetailParam : uint8
	{
		Amplitude = 0u,
		Volume,
		Pitch,
		LPFFreq,
		HPFFreq,
		Priority,
		Distance,
		Attenuation,
		RelativeRenderCost,
		AudioComponentName,
		SendOutputVolume,

		///
		MAX
	};

	struct FSignalFlowEntryKey
	{
		FSignalFlowEntryKey() = default;
		FSignalFlowEntryKey(const FAtomRuntimeId InRuntimeID, const ESignalFlowEntryType InEntryType, const uint32 InEntryID)
			: RuntimeID(InRuntimeID)
			, EntryType(InEntryType)
			, EntryID(InEntryID)
		{
		}

		friend uint32 GetTypeHash(const FSignalFlowEntryKey& Key)
		{
			return HashCombine(GetTypeHash(Key.RuntimeID), GetTypeHash(static_cast<int32>(Key.EntryType)), GetTypeHash(Key.EntryID));
		}

		bool operator==(const FSignalFlowEntryKey& InOther) const
		{
			return RuntimeID == InOther.RuntimeID && EntryType == InOther.EntryType && EntryID == InOther.EntryID;
		}

		bool operator<(const FSignalFlowEntryKey& InOther) const
		{
			if (RuntimeID != InOther.RuntimeID)
			{
				return RuntimeID < InOther.RuntimeID;
			}

			if (EntryType != InOther.EntryType)
			{
				return static_cast<int32>(EntryType) < static_cast<int32>(InOther.EntryType);
			}

			return EntryID < InOther.EntryID;
		}

		FAtomRuntimeId RuntimeID = INDEX_NONE;
		ESignalFlowEntryType EntryType = ESignalFlowEntryType::SoundSource;
		uint32 EntryID = INDEX_NONE;
	};
} // namespace
