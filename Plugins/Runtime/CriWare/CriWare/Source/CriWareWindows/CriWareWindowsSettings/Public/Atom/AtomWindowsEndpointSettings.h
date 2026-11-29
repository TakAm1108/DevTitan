/****************************************************************************
*
* CRI Middleware SDK
*
* Copyright (c) 2021 CRI Middleware Co., Ltd.
*
* Library  : CRIWARE plugin for Unreal Engine
* Module   : Module Settings for CriWare on Windows
* File     : AtomWindowsEndpointSettings.h
*
****************************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Engine/EngineTypes.h"
#include "Templates/UniquePtr.h"

#include "Atom/Atom.h"
#include "Extensions/IAtomEndpoint.h"

#if WITH_EDITOR
#include "Atom/AtomBus.h"
#include "Atom/AtomRuntime.h"
#include "Atom/AtomRuntimeManager.h"
#endif

#include "AtomWindowsEndpointSettings.generated.h"

UENUM()
enum class EAtomWindowsHardwareDevices : uint8
{
	HardwareDevice1 = 0,
	HardwareDevice2,
	HardwareDevice3,
	HardwareDevice4
};

class FAtomWindowsEndpointSettings : public IAtomEndpointSettingsProxy
{
public:
	FName AudioDeviceOverrides;
	bool bOverrideAudioDevice = false;
	bool bSendToVibrationOutput = false;
};

UCLASS()
class CRIWAREWINDOWSSETTINGS_API UAtomWindowsEndpointSettings : public UAtomEndpointSettingsBase
{
	GENERATED_BODY()

public:

	UAtomWindowsEndpointSettings(const FObjectInitializer& ObjectInitializer) 
		: Super(ObjectInitializer)
	{
	}

	/** Wheter to override the audio device mapping set in project properties for Atom Windows. */
	UPROPERTY(EditAnyWhere, Category = "Atom|SoundRenderer", meta = (InlineEditConditionToggle))
	bool bOverrideAudioDevice = false;

	/** The Audio device to override mapping set in project properties for Atom Windows. */
	UPROPERTY(EditAnyWhere, Category = "Atom|SoundRenderer", meta = (EditCondition = "bOverrideAudioDevice"))
	FName AudioDeviceOverrides = TEXT("Default Device");

	/** Outputs the sound as vibration if supported by device. */
	UPROPERTY(EditAnyWhere, Category = "Atom|SoundRenderer")
	bool bSendToVibrationOutput = false;

	virtual TUniquePtr<IAtomEndpointSettingsProxy> GetProxy() const override
	{
		FAtomWindowsEndpointSettings* Settings = new FAtomWindowsEndpointSettings();
		Settings->bOverrideAudioDevice = bOverrideAudioDevice;
		Settings->AudioDeviceOverrides = AudioDeviceOverrides;
		Settings->bSendToVibrationOutput = bSendToVibrationOutput;
		return TUniquePtr<IAtomEndpointSettingsProxy>(Settings);
	}

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override
	{
		Super::PostEditChangeProperty(PropertyChangedEvent);
#if PLATFORM_WINDOWS
		// if any of the properties changed and if settings is currently applyed to a submix,
		// we try to update the runtime to use the new settings
		for (TObjectIterator<UAtomBus> It; It; ++It)
		{
			if (UAtomBus* Bus = *It)
			{
				if (UAtomEndpoint* Endpoint = Cast<UAtomEndpoint>(Bus->Endpoint))
				{
					for (UAtomEndpointSettingsBase* EndpointSettings : Endpoint->EndpointSettings)
					{
						if (EndpointSettings == this)
						{
							if (FAtomRuntimeManager* Manager = FAtomRuntimeManager::Get())
							{
								if (FAtomRuntimeHandle Runtime = Manager->GetActiveAtomRuntime(); Runtime.IsValid())
								{
									Runtime->SetSubmixEndpoint(Bus);
								}
							}
							break;
						}
					}
				}
			}
		}
#endif
	}
#endif

#if WITH_EDITORONLY_DATA
	virtual bool IsValidForPlatform(const FString& PlatformName) const override
	{
		return PlatformName == TEXT("Windows");
	}

	virtual FString GetSettingsName() const override
	{
		return TEXT("Atom Endpoint Settings Windows");
	}

	// Cached device friendly name. 
	UPROPERTY()
	FString AudioDeviceDisplayNameOverrides;
#endif

private:

#if WITH_EDITORONLY_DATA
	/** Wheter to override the hardware device mapping set in project properties for Atom Windows. */
	UPROPERTY()
	bool bOverrideHardwareDevice_DEPRECATED = false;

	/** The Audio device to override mapping set in project properties for Atom Windows. */
	UPROPERTY()
	EAtomWindowsHardwareDevices HardwareDeviceOverrides_DEPRECATED = EAtomWindowsHardwareDevices::HardwareDevice1;
#endif
};
