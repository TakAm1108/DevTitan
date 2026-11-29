
#pragma once

#include "CoreMinimal.h"
#include "CoreTypes.h"
#include "UObject/Object.h"
#include "UObject/ObjectMacros.h"
#include "UObject/ObjectPtr.h"
#include "UObject/UObjectGlobals.h"

#include "IAtomSoundfieldFormat.generated.h"

/* UAtomSoundfieldEncodingSettingsBase: These are game thread - local, inspectable settings to define how a soundfield is getting encoded.
* For example, this may contain the order of an ambisonics sound field.
*
* IAtomSoundfieldEncodingSettingsProxy : This should contain all data from UAtomSoundfieldEncodingSettingsBase that needs to be read by an
* encoder or transcoder stream to apply the settings from an implementation of UAtomSoundfieldEncodingSettingsBase.
*/

/**
 * This interface should be used to provide a non-uclass version of the data described in
 * your implementation of UAtomSoundfieldEncodingSettingsBase. We will then pass this proxy
 * object to the soundfield stream classes.
 */
class IAtomSoundfieldEncodingSettingsProxy
{
public:
	virtual ~IAtomSoundfieldEncodingSettingsProxy() {};

	/**
	 * This should return a unique
	 * This is used so that we don't call the same encode operation multiple times for a single source being sent to identical submixes.
	 */
	virtual uint32 GetUniqueId() const = 0;

	/** This should return a new, identical encoding settings. */
	virtual TUniquePtr<IAtomSoundfieldEncodingSettingsProxy> Duplicate() const = 0;
};

/**
 * This opaque class should be used for specifying settings for how audio should be encoded
 * to your soundfield format for a given submix or file.
 */
UCLASS(config = Engine, abstract, editinlinenew, BlueprintType, MinimalAPI)
class UAtomSoundfieldEncodingSettingsBase : public UObject
{
	GENERATED_BODY()

public:
	virtual TUniquePtr<IAtomSoundfieldEncodingSettingsProxy> GetProxy() const PURE_VIRTUAL(UAtomSoundfieldEncodingSettingsBase::GetProxy, return nullptr;);
};
