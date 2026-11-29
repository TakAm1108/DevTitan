#pragma once

#include "Components/Widget.h"
#include "Delegates/IDelegateInstance.h"
#include "Styling/SlateTypes.h"
#include "Templates/SharedPointer.h"
#include "UObject/ObjectMacros.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SWidget.h"

#include "Atom/Atom.h"
#include "Atom/AtomAudioBus.h"
#include "Atom/AtomRack.h"
#include "Atom/Mixer/AtomMixerSubmix.h"

#include "SAtomSpatialVisualizer.h"
#include "AtomAudioAnalyzerRack.h"

#include "Widgets/Input/SComboButton.h"
#include "Tickable.h"

#include "AtomSpatialVisualizer.generated.h"

#define CRI_API CRIWAREATOMWIDGETS_API

struct FAtomLevelMeterDefaultColorStyle;

namespace AtomWidgets
{
	/**
	 * Constructor parameters for the visualizer.
	 */
	struct FAtomSpatialVisualizerParams
	{
		int32 NumChannels = 1;
		FAtomRuntimeId AtomRuntimeID = INDEX_NONE;
		TObjectPtr<UAtomAudioBus> AudioBus = nullptr;
		const FAtomLevelMeterDefaultColorStyle* MeterColorStyle = nullptr;

		TAttribute<ESpatialVisualizerProjectionMode> ProjectionMode = ESpatialVisualizerProjectionMode::Cube;

		/** Smoothing time constant in seconds. 0 = disabled (instant, real-time position). Higher = more lag. */
		TAttribute<float> TrailingFactor = 0.0f;

		/** Fired when the user picks a projection mode from the widget's own right-click context menu. */
		TDelegate<void(ESpatialVisualizerProjectionMode)> OnProjectionModeMenuEntryClicked;
	};

	class FAtomSpatialVisualizer : public IAudioAnalyzerRackUnit
		, public FTickableGameObject
	{
	public:
		static CRI_API const FAudioAnalyzerRackUnitTypeInfo RackUnitTypeInfo;

		CRI_API FAtomSpatialVisualizer(const FAtomSpatialVisualizerParams& Params);
		CRI_API ~FAtomSpatialVisualizer();

		CRI_API UAtomBus* GetBus() const;

		CRI_API TSharedRef<SAtomSpatialVisualizer> GetWidget() const;

		template<class T>
		TSharedRef<T> GetWidget() const
		{
			return StaticCastSharedRef<T>(Widget->AsShared());
		};

		CRI_API void Init(const int32 InNumChannels, const FAtomRuntimeId InAtomRuntimeID, TObjectPtr<UAtomAudioBus> InAudioBus);


		// Begin IAudioAnalyzerRackUnit overrides.
		virtual void SetAudioBusInfo(const FAudioBusInfo& AudioBusInfo) override
		{
			//Init(AudioBusInfo.AudioBus->GetNumChannels(), AudioBusInfo.AtomRuntimeID, AudioBusInfo.AudioBus);
		}

		CRI_API virtual TSharedRef<SDockTab> SpawnTab(const FSpawnTabArgs& Args) const override;
		// 

		// --- FTickableGameObject Interface Implementation ---
		virtual void Tick(float DeltaTime) override;
		virtual ETickableTickType GetTickableTickType() const { return ETickableTickType::Always; }
		virtual bool IsTickableWhenPaused() const override { return true; }
		virtual bool IsTickableInEditor() const override { return true; }
		virtual bool IsTickable() const override { return true; }
		virtual TStatId GetStatId() const override;
		// -----------------------------------------------------

	private:
		static CRI_API TSharedRef<IAudioAnalyzerRackUnit> MakeRackUnit(const FAudioAnalyzerRackUnitConstructParams& Params);

		TSharedRef<SWidget> BuildRackSelectorComboBox() const;
		TSharedRef<SWidget> BuildRackSelectorMenu() const;
		FText GetSelectedRackLabel() const;
		void HandleRackSelected(TWeakObjectPtr<UAtomRackBase> InRack) const;

		/** Sound Output Meter widget */
		TSharedPtr<SAtomSpatialVisualizer> Widget;
		TSharedPtr<const FExtensionBase> ContextMenuExtension;
		mutable TSharedPtr<SComboButton> RackComboButton;

		// Only sources playing through this Rack are shown. Defaults to the runtime's Master Rack.
		mutable TWeakObjectPtr<UAtomRackBase> SelectedRack;

		FAtomRuntimeId AtomRuntimeID = INDEX_NONE;

		// PlayOrder -> widget slot index. Keeps a source in the same slot for its whole lifetime,
		// instead of using its transient position in the active playback instances array.
		TMap<uint32, int32> PlayOrderToSlot;
		int32 NextFreeSlot = 0;
		TArray<int32> FreeSlots;
	};
} // namespace

#undef CRI_API

USTRUCT()
struct FAtomSpatialVisualizerRackUnitSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, config, Category = SpatialVisualizer)
	ESpatialVisualizerProjectionMode ProjectionMode = ESpatialVisualizerProjectionMode::Cube;

	/** Smoothing time constant in seconds. 0 = disabled (instant, real-time position). Higher = more lag. */
	UPROPERTY(EditAnywhere, config, Category = SpatialVisualizer, meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.0"))
	float TrailingFactor = 0.0f;
};
