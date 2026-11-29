
#pragma once

#include "CoreMinimal.h"

#include "AtomRuntime.h"
#include "Mixer/AtomMixerTrace.h"

#if ATOM_PROFILERTRACE_ENABLED

#define CRI_API CRIWARECORE_API

struct FAtomActiveSound;

namespace Atom::Trace
{
	namespace Util
	{
		CRI_API FString GetSoundBaseAssetName(const TObjectPtr<UClass> SoundClass);
		CRI_API FString GetOwnerActorLabel(const FAtomActiveSound& InActiveSound);
		CRI_API FName GetOwnerActorIconName(const FAtomActiveSound& InActiveSound);
		CRI_API FString GetAtomComponentName(const FAtomActiveSound& InActiveSound);
		CRI_API TObjectPtr<UObject> GetSoundObjectPointer(const FAtomActiveSound& InActiveSound);
	} // namespace Util

	namespace EventLog
	{
		// Add an entry to the Atom Insights Event Log that related to an Active Sound
		// Event may be customized to post custom event types to the Event Log
		CRI_API void SendActiveSoundEvent(const FAtomActiveSound& InActiveSound, const FString& Event);

		// Add an entry to the Atom Insights Event Log
		CRI_API void SendEvent(const FAtomRuntimeId AtomRuntimeID
								, const FString& Event
								, const uint32 AtomObjectID = INDEX_NONE
								, const FString& AssetPath = FString()
								, const FString& ActorLabel = FString()
								, const FString& ActorIconName = FString()
								, const FString& SoundClassName = FString());
	} // namespace EventLog

} // namespace

#undef CRI_API

#endif // UE_AUDIO_PROFILERTRACE_ENABLED
