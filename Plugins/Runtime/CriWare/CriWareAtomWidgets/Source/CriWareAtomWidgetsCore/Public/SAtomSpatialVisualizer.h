
//
// SAtomSpatialVisualizer.h
//
// A custom Slate widget that renders a spatial audio
// "peak meter" / positional visualizer for audio sources.
//
// Two projection modes are supported (switchable through a right-click context
// menu): a flat top-down view and a perspective wireframe-sphere view. Sources
// are drawn as coloured dots whose size / opacity / colour react to their
// energy level (green -> yellow -> red), and a temporal interpolation produces a
// smooth "trail" / ghosting effect for fast moving sources.
//
// Integration note: replace nothing special is required; just add this widget
// to any Slate/UMG hierarchy. If you export the symbol across modules, prefix
// the class with your own MODULE_API macro.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Styling/SlateBrush.h"
#include "Layout/Visibility.h"
#include "Input/Reply.h"
#include "HAL/CriticalSection.h"

#include "SAtomSpatialVisualizer.generated.h"

/**
 * Spatial projection modes available for the visualizer.
 */
UENUM(BlueprintType)
enum class ESpatialVisualizerProjectionMode : uint8
{
	/** Flat 2D top-down projection using the X (left/right) and Y (front/back) axes. */
	TopDown,

	/** Perspective wireframe sphere using normalized X/Y/Z coordinates. */
	Spherical,

	/** Perspective wireframe cube representing the listening room. */
	Cube
};

// Values match EAtomAudioBusChannels (CriWareCore) for a plain static_cast.
UENUM(BlueprintType)
enum class ESpatialVisualizerSpeakerLayout : uint8
{
	Mono = 0,
	Stereo = 1,
	StereoWithCenter = 2,
	Quad = 3,
	FivePointOne = 5,
	SevenPointOne = 7,
	FivePointOnePointTwo = 8,
	FivePointOnePointFour = 9,
	SevenPointOnePointTwo = 10,
	SevenPointOnePointFour = 11,
	SevenPointOnePointFourPointFour = 15
};

namespace AtomWidgets
{
	/**
	 * Definition of a single speaker within a layout.
	 */
	struct FSpeakerDef
	{
		/** Normalized position in the cube, each axis in [-1, 1]. */
		FVector Position = FVector::ZeroVector;

		/** Short channel label (e.g. "L", "C", "LFE", "Ltf"). */
		FString Label;

		/** Low-frequency-effects (subwoofer) channel. */
		bool bIsLFE = false;

		/** Overhead / height channel. */
		bool bIsHeight = false;

		/** Floor / bottom channel. */
		bool bIsBottom = false;
	};

	/**
	 * Runtime data for a single audio source.
	 *
	 * Target* fields are written by the audio/game thread through the public
	 * setters. Display* fields are smoothly interpolated toward the targets in
	 * Tick() to produce the trail / ghosting effect that is actually drawn.
	 */
	struct FAudioSourceData
	{
		/** Latest normalized target position; each axis is expected in [-1, 1]. */
		FVector TargetPosition = FVector::ZeroVector;

		/** Interpolated position actually drawn on screen (trail effect). */
		FVector DisplayPosition = FVector::ZeroVector;

		/** Latest target energy / volume in [0, 1]. */
		float TargetVolume = 0.f;

		/** Interpolated volume actually drawn on screen (trail effect). */
		float DisplayVolume = 0.f;

		float TargetAmpPeak = 0.f;
		float DisplayAmpPeak = 0.f;

		/** Whever sound is virtualized. */
		bool bVirtualized = false;

		/** Whether the source is currently emitting and should be drawn. */
		bool bActive = false;

		/** Display name shown next to the dot when the cursor is hovering it. */
		FName Name;
	};

	/**
	 * SAudioSpatialVisualizer
	 *
	 * Vector-only Slate widget. All rendering is performed directly through
	 * FSlateDrawElement (MakeLines / MakeBox); no per-frame heap allocation is
	 * performed inside OnPaint (reusable, pre-reserved scratch buffers are used).
	 */
	class CRIWAREATOMWIDGETSCORE_API SAtomSpatialVisualizer : public SCompoundWidget
	{
	public:
		/** Hard limit on the number of simultaneously tracked sources. */
		static constexpr int32 MaxAudioSources = 1024;

		DECLARE_DELEGATE_OneParam(FOnProjectionModeChanged, ESpatialVisualizerProjectionMode);

		SLATE_BEGIN_ARGS(SAtomSpatialVisualizer)
			: _MaxNumSources(MaxAudioSources)
			, _ProjectionMode(ESpatialVisualizerProjectionMode::TopDown)
			, _SpeakerLayout(ESpatialVisualizerSpeakerLayout::SevenPointOne)
			, _TrailingFactor(0.0f)
			{
			}
			/** */
			SLATE_ARGUMENT(float, MaxNumSources)

			/** Projection mode; re-read every Tick so external code can rebind it live. */
			SLATE_ATTRIBUTE(ESpatialVisualizerProjectionMode, ProjectionMode)

			/** Speaker layout used by the cube view initially. */
			SLATE_ARGUMENT(ESpatialVisualizerSpeakerLayout, SpeakerLayout)

			/** Smoothing time constant in seconds. 0 = disabled (instant, real-time position). Higher = more lag/delay. */
			SLATE_ATTRIBUTE(float, TrailingFactor)

			/** Called when the user picks a projection mode from the right-click context menu. */
			SLATE_EVENT(FOnProjectionModeChanged, OnProjectionModeChanged)
		SLATE_END_ARGS()

		/** Slate construction entry point. */
		void Construct(const FArguments& InArgs);

		//~ Begin public real-time data injection API ---------------------------

		/**
		 * Update a single source.
		 * @param Index               Source slot in [0, MaxAudioSources).
		 * @param NormalizedPosition  Position with each axis in [-1, 1].
		 * @param Volume              Energy level in [0, 1].
		 */
		void UpdateSource(int32 Index, const FVector& NormalizedPosition, float Volume);

		/**
		 * Update many sources at once. Any slot not covered by the arrays is left
		 * untouched; extra entries beyond MaxAudioSources are ignored.
		 */
		void UpdateSources(const TArray<FVector>& NormalizedPositions, const TArray<float>& Volumes);

		void UpdateSourcePeak(int32 Index, float AmpPeakLog);

		/** Configure the input log range that maps to a full-scale pulse. */
		void SetAmpPeakLogRange(float LogMin, float LogMax)
		{
			AmpPeakLogMin = LogMin;
			AmpPeakLogMax = LogMax;
		}

		/** Toggle whether a given source is active (drawn). */
		void SetSourceVirtualized(int32 Index, bool bVirtualized);

		/** Toggle whether a given source is active (drawn). */
		void SetSourceActive(int32 Index, bool bActive);

		/** Set the display name shown next to a source's dot when hovered. */
		void SetSourceName(int32 Index, FName InName);

		/** Deactivate every source and reset their volumes. */
		void ClearSources();

		//~ End public real-time data injection API -----------------------------

		/** Switch the active projection mode and request a repaint. */
		void SetProjectionMode(ESpatialVisualizerProjectionMode NewMode);

		/** @return the currently active projection mode. */
		ESpatialVisualizerProjectionMode GetProjectionMode() const { return ProjectionMode; }

		/** Select the speaker layout shown in the cube view. */
		void SetSpeakerLayout(ESpatialVisualizerSpeakerLayout NewLayout);

		/** @return the currently selected speaker layout. */
		ESpatialVisualizerSpeakerLayout GetSpeakerLayout() const { return SpeakerLayout; }

		/** Set whether virtualized sources are visible. */
		void SetVirtualizedSourcesVisible(bool bInVisible);

		/** @return whether virtualized sources are visible. */
		bool AreVirtualizedSourcesVisible() const { return bAreVirtualizedSourcesVisible; }

		/** Set the smoothing time constant at runtime. 0 = disabled (instant, real-time position). */
		void SetTrailingFactor(float InTrailingFactor) { TrailingFactor = FMath::Max(0.f, InTrailingFactor); }

		//~ Begin SWidget overrides ---------------------------------------------
		virtual int32 OnPaint(
			const FPaintArgs& Args,
			const FGeometry& AllottedGeometry,
			const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements,
			int32 LayerId,
			const FWidgetStyle& InWidgetStyle,
			bool bParentEnabled) const override;

		virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

		virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

		virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

		virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override;

		virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
		//~ End SWidget overrides ------------------------------------------------

	private:
		//~ Context menu ---------------------------------------------------------

		/** Build the right-click context menu widget offering the two projection modes. */
		TSharedRef<SWidget> BuildContextMenu();

		/** UI action bound to a menu entry; forwards to SetProjectionMode. */
		void OnProjectionModeSelected(ESpatialVisualizerProjectionMode Mode);

		/** UI action bound to a menu entry; forwards to SetSpeakerLayout. */
		void OnSpeakerLayoutSelected(ESpatialVisualizerSpeakerLayout Layout);

		/** UI action bound to a menu entry; forwards to SetVirtualizedSourcesVisible. */
		void OnToggleVirtualizedSourcesVisibility()
		{
			SetVirtualizedSourcesVisible(!bAreVirtualizedSourcesVisible);
		}

		/** Rebuild CurrentSpeakers from CurrentLayout (called on change only). */
		void RebuildSpeakerLayout();

		/** Human-readable name for a layout (used by the context menu). */
		static FText GetSpeakerLayoutDisplayName(ESpatialVisualizerSpeakerLayout Layout);

		//~ Projection maths -----------------------------------------------------

		/** Project a normalized position onto the flat top-down plane (local pixels). */
		FVector2D ProjectTopDown(const FVector& NormalizedPos, const FVector2D& Center, float HalfExtent) const;

		/** Rotate a point by the fixed view angles used by the spherical projection. */
		FVector RotateForView(const FVector& P) const;

		/** Map a raw source position (direction + relative distance to the listener) into the displayable radial range. */
		FVector MapRadialPosition(const FVector& P) const;

		/** Project a normalized position through the perspective sphere camera (local pixels). */
		FVector2D ProjectSpherical(const FVector& NormalizedPos, const FVector2D& Center, float ScreenRadius) const;

		//~ Painting helpers (all const; use pre-reserved mutable scratch buffers) --

		void PaintTopDownGrid(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;
		void PaintSphericalGrid(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;
		void PaintDirectionLabels(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;
		void PaintCube(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;
		void PaintSources(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;

		/** Map a [0,1] energy level to the red -> yellow -> green gradient (alpha scales with energy). */
		static FLinearColor GetVolumeColor(float Volume);

	private:
		//~ State ----------------------------------------------------------------

		/** Active projection mode. Refreshed from ProjectionModeAttribute every Tick. */
		ESpatialVisualizerProjectionMode ProjectionMode = ESpatialVisualizerProjectionMode::TopDown;

		/** Smoothing time constant in seconds (0 = disabled, instant). Refreshed from TrailingFactorAttribute every Tick. */
		float TrailingFactor = 0.0f;

		/** Live-bound source for ProjectionMode, polled once per Tick. */
		TAttribute<ESpatialVisualizerProjectionMode> ProjectionModeAttribute;

		/** Live-bound source for TrailingFactor, polled once per Tick. */
		TAttribute<float> TrailingFactorAttribute;

		/** Fired when the user picks a projection mode from the right-click context menu. */
		FOnProjectionModeChanged OnProjectionModeChanged;

		/** Whether virtualized sources are visible. */
		bool bAreVirtualizedSourcesVisible = false;

		/** Currently selected speaker layout (used by the cube view). */
		ESpatialVisualizerSpeakerLayout SpeakerLayout = ESpatialVisualizerSpeakerLayout::SevenPointOne;

		/** Cached speakers of SpeakerLayout; rebuilt only when the layout changes. */
		TArray<FSpeakerDef> CurrentSpeakers;

		/** Font used to label speakers in the cube view. */
		FSlateFontInfo LabelFont;

		/** True while the user is orbiting the cube with the left mouse button. */
		bool bIsDragging = false;

		/** Degrees of rotation applied per screen pixel dragged. */
		float RotationSensitivity = 0.4f;

		/** Fixed-size source pool, allocated once in Construct. */
		TArray<FAudioSourceData> Sources;

		/** Guards Target* writes (setters) against Tick() reads for thread safety. */
		mutable FCriticalSection DataGuard;

		/** Brush used to fill the source dots / glow boxes (solid white, tinted at draw time). */
		FSlateBrush PointBrush;

		/** Rounded brush used only for the per-source. */
		FSlateBrush SourceBrush;

		/**
		 * Reusable point buffer for MakeLines. Reserved once in Construct and only
		 * ever Reset() (which keeps capacity), so OnPaint performs no allocation.
		 */
		mutable TArray<FVector2D> ScratchPoints;

		//~ Tunable spherical camera parameters ---------------------------------

		float ViewYawDegrees = 0.f;
		float ViewPitchDegrees = 24.f;
		float CameraDistance = 4.0f;
		float FocalLength = 3.2f;

		//~ Radial range mapping (sources beyond the rig stay visible) --------------

		/** Maximum displayed radius for very distant sources (just outside the ring). */
		float VisibleRangeMargin = 1.12f;

		/** How quickly out-of-rig distance is compressed toward VisibleRangeMargin. */
		float RangeFalloff = 1.0f;

		//~ Amplitude-peak pulse -------------------------------------------------

		/** Incoming log-peak value that maps to no pulse (0.0). */
		float AmpPeakLogMin = 0.0f;

		/** Incoming log-peak value that maps to a full pulse (1.0). */
		float AmpPeakLogMax = 1.0f;

		/** Envelope attack speed (fast) for the pulse rising toward a new peak. */
		float PulseAttackSpeed = 45.0f;

		/** Envelope release speed (slow) for the pulse decaying after a peak. */
		float PulseReleaseSpeed = 13.0f;

		/** Fraction the dot radius can grow at a full-scale peak (e.g. 0.6 = +60%). */
		float PulseSizeScale = 1.4f;

		//~ Hover highlight -------------------------------------------------------

		/** Local-space cursor position; unset while the cursor isn't over the widget. */
		TOptional<FVector2D> HoveredLocalMousePosition;

		/** Minimum pick radius (in pixels) used to detect whether the cursor is over a source. */
		float HoverPickRadius = 12.0f;

		/** Fixed pixel amount added to a source's dot radius when hovered (same for every source, regardless of its original size). */
		float HoverSizeBonus = 1.5f;
	};
} // namespace
