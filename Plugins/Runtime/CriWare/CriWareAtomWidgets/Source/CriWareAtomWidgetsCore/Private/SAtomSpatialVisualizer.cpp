
//
// SAtomSpatialVisualizer.cpp
//
// Implementation of a spatial audio visualizer widget.

#include "SAtomSpatialVisualizer.h"

#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"

#define LOCTEXT_NAMESPACE "AtomSpatialVisualizer"

namespace AtomWidgets
{
	namespace AudioVisualizerConstants
	{
		/** Discreet bluish-grey wireframe grid colour. */
		static const FLinearColor GridColor(0.32f, 0.52f, 0.72f, 0.22f);

		/** Slightly brighter colour for the outer frame / equator. */
		static const FLinearColor FrameColor(0.45f, 0.70f, 0.95f, 0.45f);

		/** Number of subdivisions of the top-down grid, per axis. */
		static constexpr int32 TopDownDivisions = 8;

		/** Number of latitude / longitude rings used for the wireframe sphere. */
		static constexpr int32 SphereParallels = 5;
		static constexpr int32 SphereMeridians = 8;

		/** Segments per drawn circle (higher = smoother). */
		static constexpr int32 CircleSegments = 48;

		/** Base pixel radius of a source dot before energy scaling. */
		static constexpr float SourceBaseRadius = 3.0f;

		/** Additional pixel radius applied at full energy. */
		static constexpr float SourceEnergyRadius = 9.0f;
	}

	//---------------------------------------------------------------------------
	// Construction
	//---------------------------------------------------------------------------

	void SAtomSpatialVisualizer::Construct(const FArguments& InArgs)
	{
		ProjectionModeAttribute = InArgs._ProjectionMode;
		ProjectionMode = ProjectionModeAttribute.Get();
		SpeakerLayout = InArgs._SpeakerLayout;
		TrailingFactorAttribute = InArgs._TrailingFactor;
		TrailingFactor = FMath::Max(0.f, TrailingFactorAttribute.Get());
		OnProjectionModeChanged = InArgs._OnProjectionModeChanged;

		// Allocate the whole source pool once so no allocation happens later.
		Sources.SetNum(InArgs._MaxNumSources);

		// Solid white brush; the actual colour is applied per-source as a tint.
		PointBrush = FSlateColorBrush(FLinearColor::White);
		
		SourceBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
		SourceBrush.TintColor = FLinearColor::White;
		SourceBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
		SourceBrush.OutlineSettings.Width = 0.0f;

		// Small font for speaker labels in the cube view.
		LabelFont = FCoreStyle::GetDefaultFontStyle("Regular", 8);

		// Build the initial speaker table (cached; only rebuilt on layout change).
		RebuildSpeakerLayout();

		// Pre-reserve the line scratch buffer generously so MakeLines never triggers
		// a reallocation from within the (const) OnPaint path.
		ScratchPoints.Reserve(AudioVisualizerConstants::CircleSegments + 4);

		// Keep the widget awake and repainting every frame so the trail animation is
		// continuous even when no new data is being injected. The active timer simply
		// requests a redraw; the interpolation itself is done in Tick().
		SetCanTick(true);
		RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateLambda(
			[](double /*InCurrentTime*/, float /*InDeltaTime*/)
			{
				return EActiveTimerReturnType::Continue;
			}));
	}

	//---------------------------------------------------------------------------
	// Public real-time data injection
	//---------------------------------------------------------------------------

	void SAtomSpatialVisualizer::UpdateSource(int32 Index, const FVector& NormalizedPosition, float Volume)
	{
		if (!Sources.IsValidIndex(Index))
		{
			return;
		}

		FScopeLock Lock(&DataGuard);
		FAudioSourceData& Source = Sources[Index];

		// If this slot was inactive (freshly (re)assigned to a new source), snap straight to the
		// target instead of trailing in from wherever the previous occupant last was.
		if (!Source.bActive)
		{
			Source.DisplayPosition = NormalizedPosition;
			Source.DisplayVolume = FMath::Clamp(Volume, 0.f, 1.f);
		}

		Source.TargetPosition = NormalizedPosition;
		Source.TargetVolume = FMath::Clamp(Volume, 0.f, 1.f);
		Source.bActive = true;
	}

	void SAtomSpatialVisualizer::UpdateSources(const TArray<FVector>& NormalizedPositions, const TArray<float>& Volumes)
	{
		FScopeLock Lock(&DataGuard);

		const int32 Count = FMath::Min3(NormalizedPositions.Num(), Volumes.Num(), Sources.Num());
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FAudioSourceData& Source = Sources[Index];

			if (!Source.bActive)
			{
				Source.DisplayPosition = NormalizedPositions[Index];
				Source.DisplayVolume = FMath::Clamp(Volumes[Index], 0.f, 1.f);
			}

			Source.TargetPosition = NormalizedPositions[Index];
			Source.TargetVolume = FMath::Clamp(Volumes[Index], 0.f, 1.f);
			Source.bActive = true;
		}
	}

	void SAtomSpatialVisualizer::UpdateSourcePeak(int32 Index, float AmpPeakLog)
	{
		if (!Sources.IsValidIndex(Index))
		{
			return;
		}

		// Map the log-scale peak into [0, 1]. Guard against a zero-width range.
		const float Range = FMath::Max(AmpPeakLogMax - AmpPeakLogMin, UE_KINDA_SMALL_NUMBER);
		const float Normalized = FMath::Clamp((AmpPeakLog - AmpPeakLogMin) / Range, 0.f, 1.f);

		FScopeLock Lock(&DataGuard);
		Sources[Index].TargetAmpPeak = Normalized;
	}

	void SAtomSpatialVisualizer::SetSourceVirtualized(int32 Index, bool bVirtualized)
	{
		if (!Sources.IsValidIndex(Index))
		{
			return;
		}

		FScopeLock Lock(&DataGuard);
		Sources[Index].bVirtualized = bVirtualized;
	}

	void SAtomSpatialVisualizer::SetSourceActive(int32 Index, bool bActive)
	{
		if (!Sources.IsValidIndex(Index))
		{
			return;
		}

		FScopeLock Lock(&DataGuard);
		Sources[Index].bActive = bActive;
		if (!bActive)
		{
			Sources[Index].TargetVolume = 0.f;
		}
	}

	void SAtomSpatialVisualizer::SetSourceName(int32 Index, FName InName)
	{
		if (!Sources.IsValidIndex(Index))
		{
			return;
		}

		FScopeLock Lock(&DataGuard);
		Sources[Index].Name = InName;
	}

	void SAtomSpatialVisualizer::ClearSources()
	{
		FScopeLock Lock(&DataGuard);
		for (FAudioSourceData& Source : Sources)
		{
			Source.bVirtualized = false;
			Source.bActive = false;
			Source.TargetVolume = 0.f;
			Source.TargetAmpPeak = 0.f;
			Source.Name = NAME_None;
		}
	}

	void SAtomSpatialVisualizer::SetProjectionMode(ESpatialVisualizerProjectionMode NewMode)
	{
		if (ProjectionMode != NewMode)
		{
			ProjectionMode = NewMode;
			Invalidate(EInvalidateWidgetReason::Paint);
		}
	}

	void SAtomSpatialVisualizer::SetSpeakerLayout(ESpatialVisualizerSpeakerLayout NewLayout)
	{
		if (SpeakerLayout != NewLayout)
		{
			SpeakerLayout = NewLayout;
			RebuildSpeakerLayout();
			Invalidate(EInvalidateWidgetReason::Paint);
		}
	}


	FText SAtomSpatialVisualizer::GetSpeakerLayoutDisplayName(ESpatialVisualizerSpeakerLayout Layout)
	{
		switch (Layout)
		{
		case ESpatialVisualizerSpeakerLayout::FivePointOne:						return LOCTEXT("Layout_5_1", "5.1");
		case ESpatialVisualizerSpeakerLayout::SevenPointOne:						return LOCTEXT("Layout_7_1", "7.1");
		case ESpatialVisualizerSpeakerLayout::FivePointOnePointTwo:				return LOCTEXT("Layout_5_1_2", "5.1.2");
		case ESpatialVisualizerSpeakerLayout::FivePointOnePointFour:				return LOCTEXT("Layout_5_1_4", "5.1.4");
		case ESpatialVisualizerSpeakerLayout::SevenPointOnePointTwo:				return LOCTEXT("Layout_7_1_2", "7.1.2");
		case ESpatialVisualizerSpeakerLayout::SevenPointOnePointFour:				return LOCTEXT("Layout_7_1_4", "7.1.4");
		case ESpatialVisualizerSpeakerLayout::SevenPointOnePointFourPointFour:	return LOCTEXT("Layout_7_1_4_4", "7.1.4.4");
		default:	return FText::GetEmpty();
		}
	}

	void SAtomSpatialVisualizer::RebuildSpeakerLayout()
	{
		// Coordinate convention: X = left(-1)/right(+1), Y = back(-1)/front(+1),
		// Z = floor(-1)/ceiling(+1). Ear-level speakers sit around Z = 0, overhead
		// speakers near the top of the cube (Z ~ +0.9).
		CurrentSpeakers.Reset();

		// Place a speaker on the unit sphere from (azimuth, elevation) in degrees.
		auto AddPolar = [this](float AzDeg, float ElDeg, const TCHAR* Label, bool bHeight = false, bool bBottom = false)
			{
				const float Az = FMath::DegreesToRadians(AzDeg);
				const float El = FMath::DegreesToRadians(ElDeg);
				const float CosEl = FMath::Cos(El);

				FSpeakerDef Def;
				Def.Position = FVector(CosEl * FMath::Sin(Az), CosEl * FMath::Cos(Az), FMath::Sin(El));
				Def.Label = Label;
				Def.bIsHeight = bHeight;
				Def.bIsBottom = bBottom;
				CurrentSpeakers.Add(MoveTemp(Def));
			};

		// The LFE is non-directional; place it low and forward, inside the rig.
		auto AddLFE = [this]()
			{
				FSpeakerDef Def;
				Def.Position = FVector(-0.25f, 0.55f, -0.55f);
				Def.Label = TEXT("LFE");
				Def.bIsLFE = true;
				CurrentSpeakers.Add(MoveTemp(Def));
			};

		// --- Base 5.x front + LFE (shared by every layout) --------------------
		AddPolar(-30.0f, 0.0f, TEXT("FL"));   // Front left
		AddPolar(  0.0f, 0.0f, TEXT("FC"));   // Centre
		AddPolar( 30.0f, 0.0f, TEXT("FR"));   // Front right
		AddLFE();

		const bool bIs7x = (SpeakerLayout == ESpatialVisualizerSpeakerLayout::SevenPointOne ||
							SpeakerLayout == ESpatialVisualizerSpeakerLayout::SevenPointOnePointTwo ||
							SpeakerLayout == ESpatialVisualizerSpeakerLayout::SevenPointOnePointFour ||
							SpeakerLayout == ESpatialVisualizerSpeakerLayout::SevenPointOnePointFourPointFour);

		if (bIs7x)
		{
			// 7.x: side surrounds + rear surrounds.
			AddPolar( -90.0f, 0.0f, TEXT("SL"));   // Left side surround
			AddPolar(  90.0f, 0.0f, TEXT("SR"));   // Right side surround
			AddPolar(-150.0f, 0.0f, TEXT("SBL"));  // Left rear surround
			AddPolar( 150.0f, 0.0f, TEXT("SBR"));  // Right rear surround
		}
		else
		{
			// 5.x: a single pair of surrounds toward the sides/rear.
			AddPolar(-110.0f, 0.0f, TEXT("SL")); // Left surround
			AddPolar( 110.0f, 0.0f, TEXT("SR")); // Right surround
		}

		// --- Height channels (the ".Z" part) ---------------------------------
		switch (SpeakerLayout)
		{
		case ESpatialVisualizerSpeakerLayout::FivePointOnePointTwo:
		case ESpatialVisualizerSpeakerLayout::SevenPointOnePointTwo:
			// Two overhead "top middle" speakers.
			AddPolar(-90.0f, 45.0f, TEXT("TL"), /*bHeight*/ true);
			AddPolar( 90.0f, 45.0f, TEXT("TR"), true);
			break;

		case ESpatialVisualizerSpeakerLayout::FivePointOnePointFour:
		case ESpatialVisualizerSpeakerLayout::SevenPointOnePointFour:
		case ESpatialVisualizerSpeakerLayout::SevenPointOnePointFourPointFour:
			// Four overhead speakers: top front pair + top rear pair.
			AddPolar( -45.0f, 45.0f, TEXT("TFR"), true);
			AddPolar(  45.0f, 45.0f, TEXT("TFR"), true);
			AddPolar(-135.0f, 45.0f, TEXT("TLR"), true);
			AddPolar( 135.0f, 45.0f, TEXT("TRR"), true);
			break;

		default:
			break; // 5.1 and 7.1 have no height channels.
		}

		if (SpeakerLayout == ESpatialVisualizerSpeakerLayout::SevenPointOnePointFourPointFour)
		{
			AddPolar( -45.0f, -45.0f, TEXT("BFL"), false, /*bBottom*/ true);
			AddPolar(  45.0f, -45.0f, TEXT("BFR"), false, true);
			AddPolar(-135.0f, -45.0f, TEXT("BLR"), false, true);
			AddPolar( 1355.0f, -45.0f, TEXT("BRR"), false, true);
		}
	}

	void SAtomSpatialVisualizer::SetVirtualizedSourcesVisible(bool bInVisible)
	{
		if (bAreVirtualizedSourcesVisible != bInVisible)
		{
			bAreVirtualizedSourcesVisible = bInVisible;
			Invalidate(EInvalidateWidgetReason::Paint);
		}
	}

	//---------------------------------------------------------------------------
	// Tick - trail / ghosting interpolation
	//---------------------------------------------------------------------------

	void SAtomSpatialVisualizer::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
	{
		SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

		// Only poll the attribute when it's actually bound to something dynamic (e.g. a settings value).
		// A fixed/unbound attribute (just an initial value passed once) must not override what the
		// context menu (SetProjectionMode) set afterwards.
		if (ProjectionModeAttribute.IsBound())
		{
			ProjectionMode = ProjectionModeAttribute.Get(ProjectionMode);
		}
		if (TrailingFactorAttribute.IsBound())
		{
			TrailingFactor = FMath::Max(0.f, TrailingFactorAttribute.Get(TrailingFactor));
		}

		// Snapshot so the lock below stays minimal.
		const float Factor = TrailingFactor;

		FScopeLock Lock(&DataGuard);
		for (FAudioSourceData& Source : Sources)
		{
			// Factor is a time constant in seconds: 0 disables smoothing entirely (instant, real-time
			// position); higher values mean more lag. VInterpTo/FInterpTo take a speed (1/time), so
			// invert it here rather than exposing that inverted unit directly to the user.
			if (Factor <= 0.0f)
			{
				Source.DisplayPosition = Source.TargetPosition;
				Source.DisplayVolume = Source.TargetVolume;
			}
			else
			{
				const float InterpSpeed = 1.0f / Factor;
				Source.DisplayPosition = FMath::VInterpTo(Source.DisplayPosition, Source.TargetPosition, InDeltaTime, InterpSpeed);
				Source.DisplayVolume = FMath::FInterpTo(Source.DisplayVolume, Source.TargetVolume, InDeltaTime, InterpSpeed);
			}
		
			// Peak envelope: snap up quickly to a new peak, decay slowly afterwards,
			// giving the pulsing "meter" feel driven by the source's real amplitude.
			const float PeakSpeed = (Source.TargetAmpPeak > Source.DisplayAmpPeak) ? PulseAttackSpeed : PulseReleaseSpeed;
			Source.DisplayAmpPeak = FMath::FInterpTo(Source.DisplayAmpPeak, Source.TargetAmpPeak, InDeltaTime, PeakSpeed);
		}
	}

	//---------------------------------------------------------------------------
	// Right-click context menu
	//---------------------------------------------------------------------------

	FReply SAtomSpatialVisualizer::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
	{
		// Left-drag orbits the camera, but only when the cube view is active.
		if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton &&
			(ProjectionMode == ESpatialVisualizerProjectionMode::Spherical || 
			ProjectionMode == ESpatialVisualizerProjectionMode::Cube))
		{
			bIsDragging = true;
			// Capture the mouse so we keep receiving move/up events outside the widget.
			return FReply::Handled().CaptureMouse(SharedThis(this));
		}

		return FReply::Unhandled();
	}

	FReply SAtomSpatialVisualizer::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
	{
		// Track the cursor locally so PaintSources can highlight whichever source it's over.
		HoveredLocalMousePosition = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
		Invalidate(EInvalidateWidgetReason::Paint);

		if (bIsDragging &&
			(ProjectionMode == ESpatialVisualizerProjectionMode::Spherical ||
			ProjectionMode == ESpatialVisualizerProjectionMode::Cube))
		{
			// Cursor delta since the last move drives yaw (horizontal) and pitch (vertical).
			const FVector2D Delta = MouseEvent.GetCursorDelta();

			ViewYawDegrees += (float)Delta.X * RotationSensitivity;
			ViewPitchDegrees = FMath::Clamp(ViewPitchDegrees + (float)Delta.Y * RotationSensitivity, -85.f, 85.f);

			return FReply::Handled();
		}

		return FReply::Unhandled();
	}

	void SAtomSpatialVisualizer::OnMouseLeave(const FPointerEvent& MouseEvent)
	{
		SCompoundWidget::OnMouseLeave(MouseEvent);

		HoveredLocalMousePosition.Reset();
		Invalidate(EInvalidateWidgetReason::Paint);
	}

	FReply SAtomSpatialVisualizer::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
	{
		// End an in-progress orbit and release the mouse capture.
		if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && bIsDragging)
		{
			bIsDragging = false;
			return FReply::Handled().ReleaseMouseCapture();
		}

		if (MouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
		{
			// Resolve a widget path so the popup can anchor correctly.
			const FWidgetPath* EventPath = MouseEvent.GetEventPath();
			const FWidgetPath WidgetPath = EventPath ? *EventPath : FWidgetPath();

			FSlateApplication::Get().PushMenu(
				SharedThis(this),
				WidgetPath,
				BuildContextMenu(),
				MouseEvent.GetScreenSpacePosition(),
				FPopupTransitionEffect(FPopupTransitionEffect::ContextMenu));

			return FReply::Handled();
		}

		return FReply::Unhandled();
	}

	TSharedRef<SWidget> SAtomSpatialVisualizer::BuildContextMenu()
	{
		// No command list needed; we bind lambdas / SP delegates directly.
		FMenuBuilder MenuBuilder(/*bShouldCloseWindowAfterMenuSelection*/ true, nullptr);

		MenuBuilder.BeginSection("ProjectionSection", LOCTEXT("ProjectionModeHeader", "Projection Mode"));
		{
			MenuBuilder.AddMenuEntry(
				LOCTEXT("TopDownLabel", "Top-Down View"),
				LOCTEXT("TopDownTooltip", "Flat 2D projection on the X / Y axes."),
				FSlateIcon(),
				FUIAction(
					FExecuteAction::CreateSP(this, &SAtomSpatialVisualizer::OnProjectionModeSelected, ESpatialVisualizerProjectionMode::TopDown),
					FCanExecuteAction(),
					FIsActionChecked::CreateLambda([this]() { return ProjectionMode == ESpatialVisualizerProjectionMode::TopDown; })),
				NAME_None,
				EUserInterfaceActionType::RadioButton);

			MenuBuilder.AddMenuEntry(
				LOCTEXT("SphericalLabel", "3D Spherical View"),
				LOCTEXT("SphericalTooltip", "Perspective wireframe sphere using X / Y / Z (left-drag to orbit)."),
				FSlateIcon(),
				FUIAction(
					FExecuteAction::CreateSP(this, &SAtomSpatialVisualizer::OnProjectionModeSelected, ESpatialVisualizerProjectionMode::Spherical),
					FCanExecuteAction(),
					FIsActionChecked::CreateLambda([this]() { return ProjectionMode == ESpatialVisualizerProjectionMode::Spherical; })),
				NAME_None,
				EUserInterfaceActionType::RadioButton);

			MenuBuilder.AddMenuEntry(
				LOCTEXT("CubeLabel", "3D Room View"),
				LOCTEXT("CubeTooltip", "Wireframe room cube with current speaker channel mapping layout (left-drag to orbit)."),
				FSlateIcon(),
				FUIAction(
					FExecuteAction::CreateSP(this, &SAtomSpatialVisualizer::OnProjectionModeSelected, ESpatialVisualizerProjectionMode::Cube),
					FCanExecuteAction(),
					FIsActionChecked::CreateLambda([this]() { return ProjectionMode == ESpatialVisualizerProjectionMode::Cube; })),
				NAME_None,
				EUserInterfaceActionType::RadioButton);
		}
		MenuBuilder.EndSection();

		MenuBuilder.BeginSection("DisplaySection", LOCTEXT("DisplayHeader", "Display"));
		{
			MenuBuilder.AddMenuEntry(
				LOCTEXT("ShowVirtualizedLabel", "Show Virtualized Sounds"),
				LOCTEXT("ShowVirtualizedTooltip", "Toggle visibility of sounds that are currently virtualized."),
				FSlateIcon(),
				FUIAction(
					FExecuteAction::CreateSP(this, &SAtomSpatialVisualizer::OnToggleVirtualizedSourcesVisibility),
					FCanExecuteAction(),
					FIsActionChecked::CreateLambda([this]() { return bAreVirtualizedSourcesVisible; })),
				NAME_None,
				EUserInterfaceActionType::ToggleButton);
		}
		MenuBuilder.EndSection();

		return MenuBuilder.MakeWidget();
	}

	void SAtomSpatialVisualizer::OnProjectionModeSelected(ESpatialVisualizerProjectionMode Mode)
	{
		SetProjectionMode(Mode);
		OnProjectionModeChanged.ExecuteIfBound(Mode);
	}

	void SAtomSpatialVisualizer::OnSpeakerLayoutSelected(ESpatialVisualizerSpeakerLayout Layout)
	{
		SetSpeakerLayout(Layout);
	}

	//---------------------------------------------------------------------------
	// Projection maths
	//---------------------------------------------------------------------------

	FVector2D SAtomSpatialVisualizer::ProjectTopDown(const FVector& NormalizedPos, const FVector2D& Center, float HalfExtent) const
	{
		// X maps to screen horizontal, Y (front/back) maps to screen vertical.
		// Screen Y grows downward, so "front" (+Y) is drawn toward the top.
		return FVector2D(
			Center.X + NormalizedPos.X * HalfExtent,
			Center.Y - NormalizedPos.Y * HalfExtent);
	}

	FVector SAtomSpatialVisualizer::RotateForView(const FVector& P) const
	{
		// Yaw around the vertical (Z) axis.
		const float Yaw = FMath::DegreesToRadians(ViewYawDegrees);
		const float CosYaw = FMath::Cos(Yaw);
		const float SinYaw = FMath::Sin(Yaw);
		const double X1 = P.X * CosYaw - P.Y * SinYaw;
		const double Y1 = P.X * SinYaw + P.Y * CosYaw;
		const double Z1 = P.Z;

		// Pitch around the horizontal (X) axis to tilt the camera downward.
		const float Pitch = FMath::DegreesToRadians(ViewPitchDegrees);
		const float CosP = FMath::Cos(Pitch);
		const float SinP = FMath::Sin(Pitch);
		const double Y2 = Y1 * CosP - Z1 * SinP;
		const double Z2 = Y1 * SinP + Z1 * CosP;

		// After the rotation: X1 = horizontal, Z2 = vertical, Y2 = depth into screen.
		return FVector(X1, Y2, Z2);
	}

	FVector SAtomSpatialVisualizer::MapRadialPosition(const FVector& P) const
	{
		const double Distance = P.Size();
		if (Distance < UE_KINDA_SMALL_NUMBER)
		{
			return FVector::ZeroVector; // At the listener; direction is undefined.
		}

		const FVector Direction = P / Distance;

		// Inside the speaker rig, keep the true relative distance. Beyond it, compress
		// smoothly toward VisibleRangeMargin so a distant-but-audible source stays just
		// outside the ring and in view, rather than being flattened onto the boundary.
		double Radius;
		if (Distance <= 1.0)
		{
			Radius = Distance;
		}
		else
		{
			const double Excess = 1.0 - FMath::Exp(-(Distance - 1.0) / FMath::Max(RangeFalloff, 0.01f));
			Radius = 1.0 + (VisibleRangeMargin - 1.0) * Excess;
		}

		return Direction * Radius;
	}

	FVector2D SAtomSpatialVisualizer::ProjectSpherical(const FVector& NormalizedPos, const FVector2D& Center, float ScreenRadius) const
	{
		const FVector R = RotateForView(NormalizedPos);

		// Simple pin-hole perspective. Clamp the denominator so points that rotate
		// close to the camera plane never blow up or flip.
		const double Denominator = FMath::Max<double>(CameraDistance + R.Y, 0.1);
		const double Scale = FocalLength / Denominator;

		return FVector2D(
			Center.X + R.X * Scale * ScreenRadius,
			Center.Y - R.Z * Scale * ScreenRadius);
	}

	FLinearColor SAtomSpatialVisualizer::GetVolumeColor(float Volume)
	{
		Volume = FMath::Clamp(Volume, 0.f, 1.f);

		static const FLinearColor Green(0.10f, 0.90f, 0.28f, 1.0f);
		static const FLinearColor Yellow(0.96f, 0.86f, 0.12f, 1.0f);
		static const FLinearColor Red(0.95f, 0.04f, 0.04f, 1.0f);

		// Smooth green -> yellow -> red gradient.
		FLinearColor Result = (Volume < 0.5f)
			? FMath::Lerp(Red, Yellow, Volume * 2.0f)
			: FMath::Lerp(Yellow, Green, (Volume - 0.5f) * 2.0f);

		// Opacity fluctuates with energy so quiet sources fade back, but never so far
		// that a weak/red source becomes hard to spot against the dark background.
		Result.A = FMath::Lerp(0.60f, 1.0f, Volume);
		return Result;
	}

	//---------------------------------------------------------------------------
	// Painting
	//---------------------------------------------------------------------------

	int32 SAtomSpatialVisualizer::OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const
	{
		// Background grid on the base layer, sources on top.
		switch (ProjectionMode)
		{
		case ESpatialVisualizerProjectionMode::TopDown:
			PaintTopDownGrid(AllottedGeometry, OutDrawElements, LayerId);
			break;
		case ESpatialVisualizerProjectionMode::Spherical:
			PaintSphericalGrid(AllottedGeometry, OutDrawElements, LayerId);
			break;
		case ESpatialVisualizerProjectionMode::Cube:
			PaintCube(AllottedGeometry, OutDrawElements, LayerId);
			break;
		}

		PaintSources(AllottedGeometry, OutDrawElements, LayerId + 3);

		return FMath::Max(LayerId + 4, SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled));
	}

	void SAtomSpatialVisualizer::PaintTopDownGrid(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
	{
		using namespace AudioVisualizerConstants;

		const FVector2D Size = Geometry.GetLocalSize();
		const FVector2D Center = Size * 0.5f;
		const float HalfExtent = FMath::Min(Size.X, Size.Y) * 0.42f;

		const FPaintGeometry PaintGeo = Geometry.ToPaintGeometry();

		// Inner grid lines.
		for (int32 i = 0; i <= TopDownDivisions; ++i)
		{
			const float T = (float)i / (float)TopDownDivisions;      // 0..1
			const float Offset = FMath::Lerp(-HalfExtent, HalfExtent, T);

			// Vertical line.
			ScratchPoints.Reset();
			ScratchPoints.Add(FVector2D(Center.X + Offset, Center.Y - HalfExtent));
			ScratchPoints.Add(FVector2D(Center.X + Offset, Center.Y + HalfExtent));
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, ScratchPoints, ESlateDrawEffect::None, GridColor, true, 1.0f);

			// Horizontal line.
			ScratchPoints.Reset();
			ScratchPoints.Add(FVector2D(Center.X - HalfExtent, Center.Y + Offset));
			ScratchPoints.Add(FVector2D(Center.X + HalfExtent, Center.Y + Offset));
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, ScratchPoints, ESlateDrawEffect::None, GridColor, true, 1.0f);
		}

		// Brighter outer frame.
		ScratchPoints.Reset();
		ScratchPoints.Add(FVector2D(Center.X - HalfExtent, Center.Y - HalfExtent));
		ScratchPoints.Add(FVector2D(Center.X + HalfExtent, Center.Y - HalfExtent));
		ScratchPoints.Add(FVector2D(Center.X + HalfExtent, Center.Y + HalfExtent));
		ScratchPoints.Add(FVector2D(Center.X - HalfExtent, Center.Y + HalfExtent));
		ScratchPoints.Add(FVector2D(Center.X - HalfExtent, Center.Y - HalfExtent));
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, ScratchPoints, ESlateDrawEffect::None, FrameColor, true, 1.5f);
	}

	void SAtomSpatialVisualizer::PaintSphericalGrid(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
	{
		using namespace AudioVisualizerConstants;

		const FVector2D Size = Geometry.GetLocalSize();
		const FVector2D Center = Size * 0.5f;
		const float ScreenRadius = FMath::Min(Size.X, Size.Y) * 0.40f;

		const FPaintGeometry PaintGeo = Geometry.ToPaintGeometry();

		// Parallels (constant latitude circles).
		for (int32 p = 1; p < SphereParallels; ++p)
		{
			// Latitude spread symmetrically between the poles.
			const float Lat = FMath::Lerp(-HALF_PI * 0.85f, HALF_PI * 0.85f, (float)p / (float)SphereParallels);
			const float CosLat = FMath::Cos(Lat);
			const float SinLat = FMath::Sin(Lat);

			const bool bEquator = (p * 2 == SphereParallels);
			const FLinearColor LineColor = bEquator ? FrameColor : GridColor;

			ScratchPoints.Reset();
			for (int32 s = 0; s <= CircleSegments; ++s)
			{
				const float Theta = (2.0f * PI) * ((float)s / (float)CircleSegments);
				const FVector SpherePos(CosLat * FMath::Cos(Theta), CosLat * FMath::Sin(Theta), SinLat);
				ScratchPoints.Add(ProjectSpherical(SpherePos, Center, ScreenRadius));
			}
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, ScratchPoints, ESlateDrawEffect::None, LineColor, true, bEquator ? 1.4f : 1.0f);
		}

		// Meridians (constant longitude half-circles from pole to pole).
		for (int32 m = 0; m < SphereMeridians; ++m)
		{
			const float Lon = (2.0f * PI) * ((float)m / (float)SphereMeridians);
			const float CosLon = FMath::Cos(Lon);
			const float SinLon = FMath::Sin(Lon);

			ScratchPoints.Reset();
			for (int32 s = 0; s <= CircleSegments; ++s)
			{
				const float Phi = FMath::Lerp(-HALF_PI, HALF_PI, (float)s / (float)CircleSegments);
				const float CosPhi = FMath::Cos(Phi);
				const FVector SpherePos(CosPhi * CosLon, CosPhi * SinLon, FMath::Sin(Phi));
				ScratchPoints.Add(ProjectSpherical(SpherePos, Center, ScreenRadius));
			}
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, ScratchPoints, ESlateDrawEffect::None, GridColor, true, 1.0f);
		}

		// Directional / ambisonics orientation cues on top of the wireframe.
		PaintDirectionLabels(Geometry, OutDrawElements, LayerId + 1);
	}

	void SAtomSpatialVisualizer::PaintDirectionLabels(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
	{
		// Helps the user read where an ambisonics source sits. Coordinate convention:
		// +Y = Front, -Y = Rear, +X = Right, -X = Left, +Z = Top, -Z = Bottom.
		const FVector2D Size = Geometry.GetLocalSize();
		const FVector2D Center = Size * 0.5f;
		const float ScreenRadius = FMath::Min(Size.X, Size.Y) * 0.40f;
		const FPaintGeometry PaintGeo = Geometry.ToPaintGeometry();

		static const FLinearColor AxisColor(0.45f, 0.62f, 0.85f, 0.35f);
		static const FLinearColor LabelColor(0.78f, 0.90f, 1.00f, 0.95f);

		// Three principal axes drawn faintly through the sphere as orientation guides.
		static const FVector Axes[3] = { FVector(1, 0, 0), FVector(0, 1, 0), FVector(0, 0, 1) };
		for (const FVector& Axis : Axes)
		{
			ScratchPoints.Reset();
			ScratchPoints.Add(ProjectSpherical(-Axis, Center, ScreenRadius));
			ScratchPoints.Add(ProjectSpherical(Axis, Center, ScreenRadius));
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, ScratchPoints, ESlateDrawEffect::None, AxisColor, true, 1.0f);
		}

		// Cardinal direction labels, pushed slightly outside the sphere surface.
		// Directions and their (statically-constructed) label strings run in parallel
		// so no FString is allocated inside the paint path.
		static const FVector LabelDirs[6] =
		{
			FVector(0,  1,  0),  // Front
			FVector(0, -1,  0),  // Rear
			FVector(-1,  0,  0),  // Left
			FVector(1,  0,  0),  // Right
			FVector(0,  0,  1),  // Top
			FVector(0,  0, -1)   // Bottom
		};
		static const FString LabelTexts[6] =
		{
			TEXT("Front"), TEXT("Rear"), TEXT("Left"), TEXT("Right"), TEXT("Top"), TEXT("Bottom")
		};

		for (int32 i = 0; i < 6; ++i)
		{
			// Project a point just beyond the surface so text clears the wireframe.
			const FVector2D Anchor = ProjectSpherical(LabelDirs[i] * 1.18f, Center, ScreenRadius);
			// Small centring offset (approximate; avoids per-frame text measuring).
			const FVector2D LabelPos = Anchor - FVector2D(14.f, 7.f);
			FSlateDrawElement::MakeText(
				OutDrawElements,
				LayerId,
				Geometry.ToPaintGeometry(FVector2D(60.f, 14.f), FSlateLayoutTransform(LabelPos)),
				LabelTexts[i],
				LabelFont,
				ESlateDrawEffect::None,
				LabelColor);
		}
	}

	void SAtomSpatialVisualizer::PaintCube(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
	{
		using namespace AudioVisualizerConstants;

		const FVector2D Size = Geometry.GetLocalSize();
		const FVector2D Center = Size * 0.5f;
		const float ScreenRadius = FMath::Min(Size.X, Size.Y) * 0.34f;
		const FPaintGeometry PaintGeo = Geometry.ToPaintGeometry();

		// --- Wireframe cube (room boundary) -----------------------------------
		// Eight corners; corner index bits select the sign of each axis.
		FVector2D Corners[8];
		for (int32 i = 0; i < 8; ++i)
		{
			const FVector CornerPos(
				(i & 1) ? 1.0f : -1.0f,
				(i & 2) ? 1.0f : -1.0f,
				(i & 4) ? 1.0f : -1.0f);
			Corners[i] = ProjectSpherical(CornerPos, Center, ScreenRadius);
		}

		// The twelve edges connecting corners that differ by a single axis.
		static const int32 Edges[12][2] =
		{
			{0,1},{0,2},{0,4},{1,3},{1,5},{2,3},
			{2,6},{3,7},{4,5},{4,6},{5,7},{6,7}
		};

		for (const int32(&Edge)[2] : Edges)
		{
			// Emphasise the floor edges (both corners with Z = -1, i.e. index < 4).
			const bool bFloorEdge = (Edge[0] < 4 && Edge[1] < 4);
			ScratchPoints.Reset();
			ScratchPoints.Add(Corners[Edge[0]]);
			ScratchPoints.Add(Corners[Edge[1]]);
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, ScratchPoints, ESlateDrawEffect::None,
				bFloorEdge ? FrameColor : GridColor, true, bFloorEdge ? 1.4f : 1.0f);
		}

		// --- Speakers of the active layout ------------------------
		static const FLinearColor MainColor(0.82f, 0.90f, 1.00f, 0.95f);
		static const FLinearColor LfeColor(0.96f, 0.55f, 0.14f, 0.95f);
		static const FLinearColor HeightColor(0.28f, 0.86f, 0.96f, 0.95f);
		static const FLinearColor BottomColor(0.72f, 0.45f, 0.95f, 0.95f);

		for (const FSpeakerDef& Speaker : CurrentSpeakers)
		{
			const FVector2D ScreenPos = ProjectSpherical(Speaker.Position, Center, ScreenRadius);
			const FLinearColor Color =
				Speaker.bIsLFE ? LfeColor :
				Speaker.bIsHeight ? HeightColor :
				Speaker.bIsBottom ? BottomColor : MainColor;

			// Filled marker (MakeBox). Height speakers are drawn slightly larger.
			const float MarkerSize = Speaker.bIsHeight ? 11.0f : 9.0f;
			const FVector2D MarkerTopLeft = ScreenPos - FVector2D(MarkerSize * 0.5f, MarkerSize * 0.5f);
			FSlateDrawElement::MakeBox(
				OutDrawElements,
				LayerId + 1,
				Geometry.ToPaintGeometry(FVector2D(MarkerSize, MarkerSize), FSlateLayoutTransform(MarkerTopLeft)),
				&PointBrush,
				ESlateDrawEffect::None,
				Color);

			// Ring outline around the marker (MakeLines).
			//const float RingRadius = MarkerSize * 1.0f;
			//ScratchPoints.Reset();
			//for (int32 s = 0; s <= 20; ++s)
			//{
			//	const float Angle = (2.0f * PI) * ((float)s / 20.0f);
			//	ScratchPoints.Add(ScreenPos + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * RingRadius);
			//}
			//FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, PaintGeo, ScratchPoints, ESlateDrawEffect::None, Color, true, 1.1f);

			// Channel label (MakeText). Label strings are cached in CurrentSpeakers.
			const FVector2D LabelPos = ScreenPos + FVector2D(MarkerSize * 0.6f + 2.f, -MarkerSize);
			FSlateDrawElement::MakeText(
				OutDrawElements,
				LayerId + 2,
				Geometry.ToPaintGeometry(FVector2D(48.f, 14.f), FSlateLayoutTransform(LabelPos)),
				Speaker.Label,
				LabelFont,
				ESlateDrawEffect::None,
				Color);
		}
	}

	void SAtomSpatialVisualizer::PaintSources(const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
	{
		using namespace AudioVisualizerConstants;

		const FVector2D Size = Geometry.GetLocalSize();
		const FVector2D Center = Size * 0.5f;
		const float Extent = FMath::Min(Size.X, Size.Y);
		const float HalfExtent = Extent * 0.42f;

		const bool bTopDown = (ProjectionMode == ESpatialVisualizerProjectionMode::TopDown);
		const float ScreenRadius = (ProjectionMode == ESpatialVisualizerProjectionMode::Cube) ? (Extent * 0.34f) : (Extent * 0.40f);

		// Note: DisplayPosition / DisplayVolume are written only in Tick() on the game
		// thread, so no lock is needed here.
		for (const FAudioSourceData& Source : Sources)
		{
			// Skip fully idle sources; the trail keeps recently-active ones visible.
			if (!Source.bActive && Source.DisplayVolume < 0.01f)
			{
				continue;
			}

			// Skip virtualized sources if the user has hidden them.
			if (Source.bVirtualized && !bAreVirtualizedSourcesVisible)
			{
				continue;
			}

			float Volume = 1.0f;
			FLinearColor Color;

			if (Source.bVirtualized)
			{
				static const FLinearColor Blue(0.10f, 0.45f, 0.96f, 1.0f);
				Volume = 0.1f;
				Color = Blue;
			}
			else
			{
				Volume = FMath::Clamp(Source.DisplayVolume, 0.f, 1.f);
				Color = GetVolumeColor(Volume);
			}

			// Sound sources live in a RADIAL space around the listener at the centre:
			// a direction plus a relative distance, mapped onto the speaker rig. The
			// rig is a ring / sphere, so attenuation is radial, never box-shaped. Very
			// distant but audible sources are softly compressed to stay just outside
			// the ring and remain in view. Rotating the listener therefore sweeps a
			// source along a circle around the centre - the physically correct result.
			const FVector DrawPos = MapRadialPosition(Source.DisplayPosition);

			const FVector2D ScreenPos = bTopDown
				? ProjectTopDown(DrawPos, Center, HalfExtent)
				: ProjectSpherical(DrawPos, Center, ScreenRadius);

			// Perspective depth cue for the 3D views: nearer sources appear larger.
			// The factor is the same 1/(CameraDistance - depth) term used by the
			// projection, normalised so a source at the centre keeps its base size.
			float PerspectiveScale = 1.0f;
			if (!bTopDown)
			{
				const double Depth = RotateForView(DrawPos).Y;
				PerspectiveScale = (float)(CameraDistance / FMath::Max<double>(CameraDistance - Depth, 0.1));
			}

			// Dot radius grows with energy (integrated VU meter behaviour) and with
			// proximity to the camera (depth cue). The measured amplitude peak then
			// PULSES this size by a bounded multiplier, so the real level throbs the
			// dot without ever overriding the user-set volume that defines the base.
			const float BaseRadius = SourceBaseRadius + Volume * SourceEnergyRadius;
			const float PulseFactor = 1.0f + Source.DisplayAmpPeak * PulseSizeScale;
			const float DotRadius = BaseRadius * PulseFactor * PerspectiveScale;

			// Highlight the whole source (dot, drop line, ground marker) when the cursor is
			// over its dot specifically; the line/marker are never tested on their own.
			const bool bIsHovered = HoveredLocalMousePosition.IsSet()
				&& FVector2D::DistSquared(ScreenPos, *HoveredLocalMousePosition) <= FMath::Square(FMath::Max(DotRadius, HoverPickRadius));

			if (bIsHovered)
			{
				Color = FMath::Lerp(Color, FLinearColor::White, 0.12f);
				Color.A = 1.0f;
			}

			// Additive, not proportional: every source grows by the same fixed amount
			// when hovered, regardless of how big or small it already is.
			const float HoveredDotRadius = bIsHovered ? DotRadius + HoverSizeBonus : DotRadius;

			// In the cube view, a vertical drop line to the floor plane conveys the
			// source ELEVATION (its Z / height), which the horizontal circular motion
			// alone cannot show. This is an elevation read-out, not a correction:
			// the circular sweep while orbiting is the correct radial behaviour.
			if (ProjectionMode == ESpatialVisualizerProjectionMode::Cube)
			{
				const FVector FloorPos(DrawPos.X, DrawPos.Y, -1.0f);
				const FVector2D FloorScreen = ProjectSpherical(FloorPos, Center, ScreenRadius);

				// Vertical drop line from the source down to the floor plane.
				FLinearColor DropColor = Color;
				DropColor.A *= 0.35f;
				ScratchPoints.Reset();
				ScratchPoints.Add(ScreenPos);
				ScratchPoints.Add(FloorScreen);
				FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geometry.ToPaintGeometry(),
					ScratchPoints, ESlateDrawEffect::None, DropColor, true, bIsHovered ? 2.0f : 1.0f);

				// Small ground marker where the source projects onto the floor.
				FLinearColor GroundColor = Color;
				GroundColor.A *= 0.55f;
				const float GroundSize = bIsHovered ? 5.0f + HoverSizeBonus : 5.0f;
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
					Geometry.ToPaintGeometry(FVector2D(GroundSize, GroundSize),
						FSlateLayoutTransform(FloorScreen - FVector2D(GroundSize * 0.5f, GroundSize * 0.5f))),
					&PointBrush, ESlateDrawEffect::None, GroundColor);
			}

			// 1) Soft glow: a larger, low-opacity box behind the core.
			{
				FLinearColor GlowColor = Color;
				GlowColor.A *= 0.25f;
				const float GlowSize = HoveredDotRadius * 3.0f;
				const FVector2D GlowTopLeft = ScreenPos - FVector2D(GlowSize * 0.5f, GlowSize * 0.5f);
				FSlateDrawElement::MakeBox(
					OutDrawElements,
					LayerId,
					Geometry.ToPaintGeometry(FVector2D(GlowSize, GlowSize), FSlateLayoutTransform(GlowTopLeft)),
					&SourceBrush,
					ESlateDrawEffect::None,
					GlowColor);
			}

			// 2) Bright core dot (MakeBox filled square).
			{
				const float CoreSize = HoveredDotRadius;
				const FVector2D CoreTopLeft = ScreenPos - FVector2D(CoreSize * 0.5f, CoreSize * 0.5f);
				FSlateDrawElement::MakeBox(
					OutDrawElements,
					LayerId + 1,
					Geometry.ToPaintGeometry(FVector2D(CoreSize, CoreSize), FSlateLayoutTransform(CoreTopLeft)),
					&SourceBrush,
					ESlateDrawEffect::None,
					Color);
			}

			// 3) Ring outline (MakeLines) that pulses with the energy level.
			{
				const float RingRadius = HoveredDotRadius * 1.6f;
				ScratchPoints.Reset();
				for (int32 s = 0; s <= 20; ++s)
				{
					const float Angle = (2.0f * PI) * ((float)s / 20.0f);
					ScratchPoints.Add(ScreenPos + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * RingRadius);
				}
				FSlateDrawElement::MakeLines(
					OutDrawElements,
					LayerId + 1,
					Geometry.ToPaintGeometry(),
					ScratchPoints,
					ESlateDrawEffect::None,
					Color,
					true,
					1.25f);
			}

			// Name label, only for the source currently under the cursor.
			if (bIsHovered && !Source.Name.IsNone())
			{
				const FVector2D LabelPos = ScreenPos + FVector2D(HoveredDotRadius + 4.0f, -HoveredDotRadius);
				FSlateDrawElement::MakeText(
					OutDrawElements,
					LayerId + 2,
					Geometry.ToPaintGeometry(FVector2D(160.f, 14.f), FSlateLayoutTransform(LabelPos)),
					FText::FromName(Source.Name),
					LabelFont,
					ESlateDrawEffect::None,
					FLinearColor::White);
			}
		}
	}
} // namespace

#undef LOCTEXT_NAMESPACE
