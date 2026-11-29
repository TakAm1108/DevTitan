
#pragma once

#include "Delegates/DelegateCombinations.h"
#include "Engine/DeveloperSettings.h"

#include "Settings/AtomVisibleColumnsSettings.h"

#include "AtomEventLogSettings.generated.h"

#define LOCTEXT_NAMESPACE "AtomInsights"

/** FAtomEventLogCustomEvents
 *
 * Custom event types that can be filtered by in the Event Log
 */
USTRUCT()
struct FAtomEventLogCustomEvents
{
	GENERATED_BODY()

	/** 
	* The names of any custom events that can be sent to the Event Log.
	* This should match the event name used to send the event to the Event Log.
	*/
	UPROPERTY(EditAnywhere, config, Category = EventLog, meta = (DisplayName = "Custom event names"))
	TSet<FString> EventNames;
};

/** FAtomEventLogVisibleColumns
 *
 * Control which columns are visible in the Atom Event Log tab.
 */
USTRUCT()
struct FAtomEventLogVisibleColumns : public FAtomVisibleColumnsSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, config, Category = EventLog)
	bool bCacheStatus = true;

	UPROPERTY(EditAnywhere, config, Category = EventLog)
	bool bMessageID = false;

	UPROPERTY(EditAnywhere, config, Category = EventLog)
	bool bTimestamp = true;

	UPROPERTY(EditAnywhere, config, Category = EventLog)
	bool bPlayOrder = true;

	UPROPERTY(EditAnywhere, config, Category = EventLog)
	bool bEvent = true;

	UPROPERTY(EditAnywhere, config, Category = EventLog)
	bool bAsset = true;

	UPROPERTY(EditAnywhere, config, Category = EventLog)
	bool bActor = true;

	UPROPERTY(EditAnywhere, config, Category = EventLog)
	bool bCategory = true;

	virtual const FProperty* FindProperty(const FName& PropertyName) const override
	{
		return StaticStruct()->FindPropertyByName(PropertyName);
	}
};

USTRUCT()
struct FAtomEventLogSettings
{
	GENERATED_BODY()

	/** Which event types are being filtered by in the Event Log - hidden in the Editor Preferences */
	UPROPERTY(config, meta = (HideInDetailPanel))
	TSet<FString> EventFilters;

	/** 
	* Categories for custom events being sent to the Atom Insights Event Log.
	* These categories and events will appear in the event filter menu.
	*/
	UPROPERTY(EditAnywhere, config, Category = EventLog, meta = (DisplayName = "Custom Event Log categories"))
	TMap<FString, FAtomEventLogCustomEvents> CustomCategoriesToEvents;

	/** Visibility of columns in the Event Log tab */
	UPROPERTY(EditAnywhere, config, Category = EventLog)
	FAtomEventLogVisibleColumns VisibleColumns;

#if WITH_EDITOR
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnReadEventLogSettings, const FAtomEventLogSettings&);
	static CRIWAREATOMINSIGHTS_API FOnReadEventLogSettings OnReadSettings;

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnWriteEventLogSettings, FAtomEventLogSettings&);
	static CRIWAREATOMINSIGHTS_API FOnWriteEventLogSettings OnWriteSettings;

	DECLARE_MULTICAST_DELEGATE(FOnRequestReadEventLogSettings);
	static CRIWAREATOMINSIGHTS_API FOnRequestReadEventLogSettings OnRequestReadSettings;

	DECLARE_MULTICAST_DELEGATE(FOnRequestWriteEventLogSettings);
	static CRIWAREATOMINSIGHTS_API FOnRequestWriteEventLogSettings OnRequestWriteSettings;
#endif // WITH_EDITOR
};

#undef LOCTEXT_NAMESPACE