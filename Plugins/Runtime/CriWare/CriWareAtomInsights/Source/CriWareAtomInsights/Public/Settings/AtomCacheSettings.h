
#pragma once

#include "Delegates/DelegateCombinations.h"

#include "AtomCacheSettings.generated.h"

/** EStopAtomCacheWhenPausedBehaviour
 *
 * Controls whether the cache stops collecting new data when paused.
 */
UENUM()
enum class EStopAtomCacheWhenPausedBehaviour : uint8
{
	/** Stops caching new data when the cache playhead is paused in the cache region marked for deletion. */
	WhenMarkedForDeletion			UMETA(DisplayName = "When marked for deletion"),

	/** Always stops caching new data when paused. */
	Always							UMETA(DisplayName = "Always"),

	/** Never stops caching new data. When the cache playhead is paused in the cache region being deleted, the cache will resume. */
	Never							UMETA(DisplayName = "Never")
};

USTRUCT()
struct FAtomCacheSettings
{
	GENERATED_BODY()

	static constexpr uint32 MinCacheSizeMB = 8u;
	static constexpr uint32 MaxCacheSizeMB = 512u;
	static constexpr uint32 DefaultCacheSizeMB = 32u;

	static constexpr float MinNudgeStepSeconds = 0.1f;
	static constexpr float MaxNudgeStepSeconds = 5.0f;
	static constexpr float DefaultNudgeStepSeconds = 0.5f;

	static constexpr EStopAtomCacheWhenPausedBehaviour DefaultStopCacheWhenPausedBehaviour = EStopAtomCacheWhenPausedBehaviour::WhenMarkedForDeletion;

	/** Whether to show cache stats in the Atom Insights toolbar. */
	UPROPERTY(EditAnywhere, config, Category = Cache)
	bool bShowCacheStats = true;

	/** When the time marker is paused, controls whether the cache also stops collecting new data. */
	UPROPERTY(EditAnywhere, config, Category = Cache, meta = (
		DisplayName = "Stop Cache When Paused",
		ToolTip = "Controls whether the cache stops collecting new data when paused."))
	EStopAtomCacheWhenPausedBehaviour StopCacheWhenPausedBehaviour = DefaultStopCacheWhenPausedBehaviour;

	/** Maximum cache size. Changing this value will reset the current cache. Rounded up to the nearest power of 2. */
	UPROPERTY(EditAnywhere, config, Category = Cache, meta = (
		DisplayName = "Cache Size",
		ToolTip = "Maximum cache size in megabytes (default: 32). Changing this value will reset the current cache. Rounded up to the nearest power of 2.",
		ClampMin = "8", UIMin = "8",
		ClampMax = "512", UIMax = "512",
		Units = "Megabytes"))
	uint32 CacheSizeMB = DefaultCacheSizeMB;

	/** Amount the cache playhead moves when nudged back or forward. */
	UPROPERTY(EditAnywhere, config, Category = Cache, meta = (
		DisplayName = "Cache Nudge Step",
		ToolTip = "Amount in seconds the cache playhead moves when nudged back or forward (default: 0.5).",
		ClampMin = "0.1", UIMin = "0.1",
		ClampMax = "5.0", UIMax = "5.0",
		Units = "Seconds"))
	float NudgeStepSeconds = DefaultNudgeStepSeconds;

	DECLARE_MULTICAST_DELEGATE(FOnCacheSizeSettingsChanged);
	static CRIWAREATOMINSIGHTS_API FOnCacheSizeSettingsChanged OnCacheSizeSettingsChanged;
};
