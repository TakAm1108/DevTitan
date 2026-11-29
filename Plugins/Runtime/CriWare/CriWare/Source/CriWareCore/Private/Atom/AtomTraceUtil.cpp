
#include "Atom/AtomTraceUtil.h"

#include "Styling/SlateIconFinder.h"
#include "Trace/Trace.h"

#include "Atom/AtomActiveSound.h"
#include "Atom/AtomComponent.h"
#include "Atom/AtomRuntime.h"

#if ATOM_PROFILERTRACE_ENABLED

UE_TRACE_EVENT_BEGIN(CriWareAtom, EventLog)
	UE_TRACE_EVENT_FIELD(uint32, RuntimeID)
	UE_TRACE_EVENT_FIELD(uint64, Timestamp)
	UE_TRACE_EVENT_FIELD(uint32, PlayOrder)
	UE_TRACE_EVENT_FIELD(UE::Trace::WideString, AssetPath)
	UE_TRACE_EVENT_FIELD(UE::Trace::WideString, EventLogName)
	UE_TRACE_EVENT_FIELD(UE::Trace::WideString, ActorLabel)
	UE_TRACE_EVENT_FIELD(UE::Trace::WideString, ActorIconName)
	UE_TRACE_EVENT_FIELD(UE::Trace::WideString, SoundClassName)
UE_TRACE_EVENT_END()

namespace Atom::Trace
{
	namespace Private
	{
		const FString AtomSoundCue = TEXT("AtomSoundCue");
		const FString AtomSoundWave = TEXT("AtomSoundWave");
		const FString AtomExternalSound = TEXT("AtomExternalSound");
		const FString AtomSoundWaveProcedural = TEXT("AtomSoundWaveProcedural");

		bool NameMatchesBaseAtomAsset(const FString& SoundClassName)
		{
			return SoundClassName == AtomSoundCue
				|| SoundClassName == AtomSoundWave
				|| SoundClassName == AtomExternalSound
				|| SoundClassName == AtomSoundWaveProcedural;
		}
	}

	namespace Util
	{
		FString GetSoundBaseAssetName(const TObjectPtr<UClass> SoundClass)
		{
			if (SoundClass == nullptr)
			{
				return FString();
			}

			TObjectPtr<UClass> SoundSuperClass = SoundClass->GetSuperClass();
			FString SoundClassName = SoundClass->GetName();
			while (!Private::NameMatchesBaseAtomAsset(SoundClassName) && !SoundClassName.IsEmpty())
			{
				SoundClassName = SoundSuperClass ? SoundSuperClass->GetName() : FString();
				SoundSuperClass = SoundSuperClass ? SoundSuperClass->GetSuperClass() : nullptr;
			}

			return SoundClassName;
		}

		FString GetOwnerActorLabel(const FAtomActiveSound& InActiveSound)
		{
			if (const TObjectPtr<UAtomComponent> AtomComponent = UAtomComponent::GetAtomComponentFromID(InActiveSound.GetAtomComponentID()))
			{
				if (const AActor* OwnerActor = AtomComponent->GetOwner())
				{
					return OwnerActor->GetActorNameOrLabel();
				}
			}

			return InActiveSound.GetOwnerName();
		}

		FString GetAtomComponentName(const FAtomActiveSound& InActiveSound)
		{
			if (const TObjectPtr<UAtomComponent> AtomComponent = UAtomComponent::GetAtomComponentFromID(InActiveSound.GetAtomComponentID()))
			{
				return AtomComponent->GetName();
			}

			return FString();
		}

		FName GetOwnerActorIconName(const FAtomActiveSound& InActiveSound)
		{
#if WITH_EDITOR
			if (const TObjectPtr<UAtomComponent> AtomComponent = UAtomComponent::GetAtomComponentFromID(InActiveSound.GetAtomComponentID()))
			{
				if (const AActor* OwnerActor = AtomComponent->GetOwner())
				{
					FName IconName = OwnerActor->GetCustomIconName();
					if (IconName == NAME_None)
					{
						// Actor didn't specify an icon - fallback on the class icon
						return FSlateIconFinder::FindIconForClass(OwnerActor->GetClass()).GetStyleName();
					}
				}
			}
#endif // WITH_EDITOR

			return NAME_None;
		}

		TObjectPtr<UObject> GetSoundObjectPointer(const FAtomActiveSound& InActiveSound)
		{
			return InActiveSound.GetSound() != nullptr ? FSoftObjectPath(InActiveSound.GetSound()->GetPathName()).ResolveObject() : nullptr;
		}
	} // namespace Util

	namespace EventLog
	{
		void SendActiveSoundEvent(const FAtomActiveSound& InActiveSound, const FString& Event)
		{
			const bool bChannelEnabled = UE_TRACE_CHANNELEXPR_IS_ENABLED(AtomMixerChannel);

			if (bChannelEnabled && InActiveSound.GetAtomRuntime())
			{
				const TObjectPtr<UObject> SoundObjectPtr = Util::GetSoundObjectPointer(InActiveSound);
				if (SoundObjectPtr == nullptr)
				{
					return;
				}

				SendEvent(InActiveSound.GetAtomRuntime()->GetAtomRuntimeID()
						, Event
						, InActiveSound.GetPlayOrder()
						, SoundObjectPtr->GetPathName()
						, Util::GetOwnerActorLabel(InActiveSound)
						, Util::GetOwnerActorIconName(InActiveSound).ToString()
						, Util::GetSoundBaseAssetName(SoundObjectPtr->GetClass()));
			}
		}

		void SendEvent(const FAtomRuntimeId AtomRuntimeID, const FString& Event, const uint32 AtomObjectID, const FString& AssetPath, const FString& ActorLabel, const FString& ActorIconName, const FString& SoundClassName)
		{
			const bool bChannelEnabled = UE_TRACE_CHANNELEXPR_IS_ENABLED(AtomMixerChannel);

			if (bChannelEnabled)
			{
				UE_TRACE_LOG(CriWareAtom, EventLog, AtomMixerChannel)
					<< EventLog.RuntimeID(AtomRuntimeID)
					<< EventLog.Timestamp(FPlatformTime::Cycles64())
					<< EventLog.PlayOrder(AtomObjectID)
					<< EventLog.AssetPath(*AssetPath)
					<< EventLog.EventLogName(*Event)
					<< EventLog.ActorLabel(*ActorLabel)
					<< EventLog.ActorIconName(*ActorIconName)
					<< EventLog.SoundClassName(*SoundClassName);
			}
		}
	} // namespace EventLog

} // namespace

#endif // ATOM_PROFILERTRACE_ENABLED