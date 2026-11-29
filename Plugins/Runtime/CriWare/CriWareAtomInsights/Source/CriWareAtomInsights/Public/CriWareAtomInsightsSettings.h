
#pragma once

#include "Engine/DeveloperSettings.h"

#include "Settings/AtomCacheSettings.h"
#include "SAtomSpatialVisualizer.h"

#include "CriWareAtomInsightsSettings.generated.h"

UCLASS(config = CriWareAtomInsights)
class CRIWAREATOMINSIGHTS_API UCriWareAtomInsightsSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Settings for the Cache */
	UPROPERTY(EditAnywhere, config, Category = Cache, meta = (ShowOnlyInnerProperties))
	FAtomCacheSettings CacheSettings;

	/** Projection mode used by the Spatial View dashboard tab. */
	UPROPERTY(EditAnywhere, config, Category = SpatialVisualizer)
	ESpatialVisualizerProjectionMode SpatialVisualizerProjectionMode = ESpatialVisualizerProjectionMode::Cube;

	/** Smoothing time constant in seconds for the Spatial View dashboard tab. 0 = disabled (instant). */
	UPROPERTY(EditAnywhere, config, Category = SpatialVisualizer, meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float SpatialVisualizerTrailingFactor = 0.0f;

	static FString GetAtomInsightsConfigFilename();

#if WITH_EDITOR
	virtual void PostEditChangeChainProperty(struct FPropertyChangedChainEvent& PropertyChangedEvent) override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	void SaveCacheSettings();

private:
	virtual FName GetContainerName() const override { return TEXT("Editor"); }
	virtual FName GetCategoryName() const override { return TEXT("CriWare"); }
	virtual FName GetSectionName() const override { return TEXT("Atom Insights"); }

#if WITH_EDITOR
	virtual FText GetSectionText() const override;
#endif

	void SavePropertyToConfigFile(const FProperty* const PropertyToSave);
};
