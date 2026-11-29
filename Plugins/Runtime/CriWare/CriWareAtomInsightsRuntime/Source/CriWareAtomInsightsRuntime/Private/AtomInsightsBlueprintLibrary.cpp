
#include "AtomInsightsBlueprintLibrary.h"

#include "Engine/Engine.h"
#include "Styling/SlateIconFinder.h"
#include "UObject/Object.h"

#include "Atom/AtomTraceUtil.h"
#include "Atom/AtomRuntimeManager.h"
#include "Atom/AtomRuntime.h"
#include "Atom/Mixer/AtomMixerTrace.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AtomInsightsBlueprintLibrary)

void UAtomInsightsBlueprintLibrary::LogAtomInsightsEvent(const UObject* WorldContextObject, const FString& EventName, const UAtomSoundBase* SoundAsset, const AActor* Actor)
{
#if ATOM_PROFILERTRACE_ENABLED
	if (GEngine == nullptr || !GEngine->UseSound())
	{
		return;
	}

	const TObjectPtr<UWorld> ThisWorld = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	if (ThisWorld == nullptr || !ThisWorld->bAllowAudioPlayback)
	{
		return;
	}

	if (const FAtomRuntimeHandle AtomRuntime = FAtomRuntimeManager::GetAtomRuntimeFromWorld(ThisWorld))
	{
		const TObjectPtr<UObject> SoundObjectPtr = SoundAsset != nullptr ? FSoftObjectPath(SoundAsset->GetPathName()).ResolveObject() : nullptr;
		const FString AssetPathName = SoundObjectPtr != nullptr ? SoundObjectPtr->GetPathName() : FString();
		const FString SoundBaseClassName = SoundObjectPtr != nullptr ? Atom::Trace::Util::GetSoundBaseAssetName(SoundObjectPtr->GetClass()) : FString();

		const FString ActorLabel = Actor != nullptr ? Actor->GetActorNameOrLabel() : FString();
		FString ActorIconName;
#if WITH_EDITOR
		if (Actor != nullptr)
		{
			FName IconName = Actor->GetCustomIconName();
			if (IconName == NAME_None)
			{
				// Actor didn't specify an icon - fallback on the class icon
				IconName = FSlateIconFinder::FindIconForClass(Actor->GetClass()).GetStyleName();
			}

			ActorIconName = IconName.ToString();
		}
#endif // WITH_EDITOR

		Atom::Trace::EventLog::SendEvent(AtomRuntime->GetAtomRuntimeID(), EventName, INDEX_NONE, AssetPathName, ActorLabel, ActorIconName, SoundBaseClassName);
	}
#endif // ATOM_PROFILERTRACE_ENABLED
}

void UAtomInsightsBlueprintLibrary::LogAtomInsightsEventForAtomComponent(const UObject* WorldContextObject, const FString& EventName, const UAtomComponent* AtomComponent)
{
#if ATOM_PROFILERTRACE_ENABLED
	if (GEngine == nullptr || !GEngine->UseSound() || AtomComponent == nullptr)
	{
		return;
	}

	const TObjectPtr<UWorld> ThisWorld = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	if (ThisWorld == nullptr || !ThisWorld->bAllowAudioPlayback)
	{
		return;
	}

	if (FAtomRuntimeHandle AtomRuntime = FAtomRuntimeManager::GetAtomRuntimeFromWorld(ThisWorld))
	{
		const FAtomRuntimeId AtomRuntimeID = AtomRuntime->GetAtomRuntimeID();
		AtomRuntime->SendCommandToActiveSounds(AtomComponent->GetAtomComponentID(), [AtomRuntimeID, EventName](FAtomActiveSound& ActiveSound)
		{
			FAtomRuntimeManager* RuntimeManager = GCriWare->GetCriWareCore()->GetAtomRuntimeManager();

			if (RuntimeManager)
			{
				FAtomRuntimeHandle AtomRuntime = RuntimeManager->GetAtomRuntime(AtomRuntimeID);
				if (AtomRuntime.IsValid())
				{
					Atom::Trace::EventLog::SendActiveSoundEvent(ActiveSound, EventName);
				}
			}
		});

	}
#endif // ATOM_PROFILERTRACE_ENABLED
}