#pragma once

#include "CoreMinimal.h"
#include "Delegates/Delegate.h"

#include "Atom/Atom.h"
#include "Atom/AtomRuntime.h"

// Forward Declarations
class UAtomRackBase;
class ICriWarePlatformAtom;
enum class EAtomAudioRouting : uint8;
#if WITH_EDITOR
class UAtomToAudioComponent;
class AActor;
class UWorld;
#endif

class FAtomRuntimeUnrealAudio
	: public FAtomRuntime
{
public:

	FAtomRuntimeUnrealAudio(ICriWarePlatformAtom* InPlatformAtom);
	virtual ~FAtomRuntimeUnrealAudio();

	//~ FAtomRuntime interface 
	virtual void InitializePlatformAtomLibrary() override;
	virtual void FinalizePlatformAtomLibrary() override;
	virtual FCriAtomExAsrRackId LoadPlatformAtomRack(const FAtomRackInitParams& InitParams) override;

	FORCEINLINE virtual CriAtomSoundRendererType GetPlatformAtomExSoundRendererType(EAtomSoundRendererType RendererType) override
	{
		return GetAtomExSoundRendererTypeForUnrealAudio(RendererType);
	}

	FORCEINLINE virtual int32 GetPlatformSoundRendererNumChannels(EAtomSoundRendererType RendererType) override
	{
		return GetAtomExSoundRendererNumChannelsForUnrealAudio(RendererType);
	}

	FORCEINLINE virtual int32 GetPlatformSoundRendererNumPorts(EAtomSoundRendererType RendererType) override
	{
		return GetAtomExSoundRendererNumPortsForUnrealAudio(RendererType);
	}

	FORCEINLINE virtual CriAtomSoundRendererType GetPlatformSoundfieldAtomExSoundRendererType(EAtomSoundfieldRendererType SoundfieldRendererType, IAtomSoundfieldEncodingSettingsProxy*) override
	{
		return GetSoundfieldAtomExSoundRendererType(EAtomSoundfieldRendererType::Default);
	}

	FORCEINLINE virtual int32 GetPlatformSoundfieldRendererNumChannels(EAtomSoundfieldRendererType SoundfieldRendererType, IAtomSoundfieldEncodingSettingsProxy*) override
	{
		return GetSoundfieldAtomExSoundRendererNumChannels(EAtomSoundfieldRendererType::Default);
	}

	FORCEINLINE virtual CriAtomSpeakerMapping GetPlatformSoundfieldRendererSpeakerMapping(EAtomSoundfieldRendererType SoundfieldRendererType, IAtomSoundfieldEncodingSettingsProxy*) override
	{
		return GetSoundfieldAtomExSoundRendererSpeakerMapping(EAtomSoundfieldRendererType::Default);
	}

	virtual bool IsUsingUnrealSoundRenderer() const override { return true; }

	void StartAudioRouting(EAtomAudioRouting Routing);
	void StopAudioRouting();
	EAtomAudioRouting GetCurrentAudioRouting() const { return CurrentAudioRouting; };

private:

	EAtomAudioRouting CurrentAudioRouting;
	FDelegateHandle OnPostEngineInitHandle;

#if WITH_EDITOR
	TStrongObjectPtr<UAtomToAudioComponent> EditorAtomToAudioComponent = nullptr;
	TStrongObjectPtr<UWorld> World = nullptr;

	FDelegateHandle BeginPIEHandle;
	FDelegateHandle EndPIEHandle;
#endif

	static CriAtomSoundRendererType GetAtomExSoundRendererTypeForUnrealAudio(EAtomSoundRendererType RendererType);
	static int32 GetAtomExSoundRendererNumChannelsForUnrealAudio(EAtomSoundRendererType RendererType);
	static int32 GetAtomExSoundRendererNumPortsForUnrealAudio(EAtomSoundRendererType RendererType);
};