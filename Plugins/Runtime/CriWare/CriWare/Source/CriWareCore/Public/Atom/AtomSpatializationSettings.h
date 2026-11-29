#pragma once

#include "CoreMinimal.h"
#include "CoreTypes.h"
#include "UObject/Object.h"
#include "UObject/ObjectMacros.h"
#include "UObject/ObjectPtr.h"
#include "UObject/UObjectGlobals.h"

#include "Extensions/IAtomSoundfieldFormat.h"

#include "AtomSpatializationSettings.generated.h"

#define CRI_API CRIWARECORE_API

UENUM(BlueprintType)
enum class EAtomSoundObjectLimit : uint8
{
	// Minimum pool for mobile/legacy spatializers
	ObjectLimit16  UMETA(DisplayName = "16 Objects"),

	// Standard pool for modern spatial audio beds
	ObjectLimit32  UMETA(DisplayName = "32 Objects"),

	// High-density pool for complex cinematic scenes
	ObjectLimit64  UMETA(DisplayName = "64 Objects"),

	// Maximum supported object limit
	ObjectLimit128 UMETA(DisplayName = "128 Objects")
};

UCLASS()
class UAtomSoundObjectSettings : public UAtomSoundfieldEncodingSettingsBase
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, Category = "Soundfield", meta = (DisplayName = "Maximum Spatial Objects", ToolTip = "Maximum objects sent to the Atmos/Ambisonic encoder."))
	EAtomSoundObjectLimit MaxSpatialObjects = EAtomSoundObjectLimit::ObjectLimit32;

	UFUNCTION(BlueprintPure, Category = "Soundfield|Object Based Audio")
	CRI_API int32 GetMaxObjectCount() const;

	CRI_API virtual TUniquePtr<IAtomSoundfieldEncodingSettingsProxy> GetProxy() const override;
};

UCLASS()
class UAtomAmbisonicsSettings : public UAtomSoundfieldEncodingSettingsBase
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, Category = "Soundfield", meta = (DisplayName = "Ambisonics Order", UImin = "1", UIMax = "7", ToolTip = "The order of ambisonics encoding. Higher orders provide better spatial resolution at the cost of more audio channels."))
	int32 AmbisonicsOrder = 3;

	UFUNCTION(BlueprintPure, Category = "Soundfield|Ambisonics")
	CRI_API int32 GetAmbisonicsNumChannels() const;

	CRI_API virtual TUniquePtr<IAtomSoundfieldEncodingSettingsProxy> GetProxy() const override;
};

#undef CRI_API
