
#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"

#include "AtomInsightsBlueprintLibrary.generated.h"

class AActor;
class UAtomComponent;
class UObject;
class UAtomSoundBase;

#define UE_API CRIWAREATOMINSIGHTSRUNTIME_API

/** Static class with useful gameplay utility functions that can be called from both Blueprint and C++ */
UCLASS(meta = (ScriptName = "AtomInsightsBlueprintLibrary"), MinimalAPI)
class UAtomInsightsBlueprintLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Send an event message to the Atom Insights event log.
	 * The filter category for the event can be added in the Atom Insights editor preferences
	 * Requires the Atom Insights plug-in to be enabled.
	 * @param EventName - the name that will appear in the event log for this event.
	 * @param SoundAsset (optional) - the sound asset associated with this event.
	 * @param Actor (optional) - the actor associated with this event.
	 */
	UFUNCTION(BlueprintCallable, Category = "Atom|AtomInsights", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "2"))
	static UE_API void LogAtomInsightsEvent(const UObject* WorldContextObject, const FString& EventName, const UAtomSoundBase* SoundAsset = nullptr, const AActor* Actor = nullptr);

	/**
	 * Send an event message to the Atom Insights event log for a given AtomComponent.
	 * The filter category for the event can be added in the Atom Insights editor preferences
	 * Requires the Audio Insights plug-in to be enabled.
	 * @param EventName - the name that will appear in the event log for this event
	 * @param AtomComponent - the AtomComponent associated with this event
	 */
	UFUNCTION(BlueprintCallable, Category = "Atom|AtomInsights", meta = (WorldContext = "WorldContextObject"))
	static UE_API void LogAtomInsightsEventForAtomComponent(const UObject* WorldContextObject, const FString& EventName, const class UAtomComponent* AtomComponent);

};

#undef UE_API