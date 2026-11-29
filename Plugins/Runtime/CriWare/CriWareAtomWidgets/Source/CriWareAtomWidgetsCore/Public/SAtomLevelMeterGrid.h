// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

#include "AtomWidgetsStyle.h"
#include "AtomLevelMeterStyle.h"
#include "AtomLevelMeterTypes.h"
#include "SAtomLevelMeter.h"

#define CRI_API CRIWAREATOMWIDGETSCORE_API

class FPaintArgs;
class FSlateWindowElementList;

/**
 * Grid of small dots, one per channel, that grow/shrink with the channel's level.
 * Alternative to SAtomLevelMeter for buses/racks with too many channels (e.g. object-based
 * audio with up to 128 channels) to render as individual meter bars: channels wrap onto a
 * new row after MaxColumns, so the widget grows down instead of unboundedly sideways.
 */
class SAtomLevelMeterGrid
	: public SAtomLevelMeterBase
{
public:

	SLATE_BEGIN_ARGS(SAtomLevelMeterGrid)
		: _MaxColumns(10)
		, _BackgroundColor(FLinearColor::Transparent)
		, _MeterBackgroundColor(FLinearColor::Gray)
		, _MeterValueColor(FLinearColor::Green)
		, _MeterPeakColor(FLinearColor::White)
		, _Style(&AtomWidgets::FSlateStyle::Get().GetWidgetStyle<FAtomLevelMeterStyle>("AtomLevelMeter.Style"))
	{
	}
		/** Maximum number of dots per row before wrapping onto a new row. */
		SLATE_ARGUMENT(int32, MaxColumns)

		/** The color to draw the widget's own background in. */
		SLATE_ATTRIBUTE(FSlateColor, BackgroundColor)

		/** The color of a dot's "off" backing circle. */
		SLATE_ATTRIBUTE(FSlateColor, MeterBackgroundColor)

		/** The color of a dot's level-driven foreground circle. */
		SLATE_ATTRIBUTE(FSlateColor, MeterValueColor)

		/** The color of the held-peak ring drawn around a dot. */
		SLATE_ATTRIBUTE(FSlateColor, MeterPeakColor)

		/** The style used to draw the meter (only ValueRangeDb / Font are used here). */
		SLATE_STYLE_ARGUMENT(FAtomLevelMeterStyle, Style)

		/** A value representing the audio meter value, one entry per channel. */
		SLATE_ATTRIBUTE(TArray<FAtomLevelMeterChannelInfo>, MeterChannelInfo)

	SLATE_END_ARGS()

	CRI_API SAtomLevelMeterGrid();

	CRI_API void Construct(const FArguments& InArgs);

	CRI_API virtual void SetMeterChannelInfo(const TAttribute<TArray<FAtomLevelMeterChannelInfo>>& InMeterChannelInfo) override;
	CRI_API virtual TArray<FAtomLevelMeterChannelInfo> GetMeterChannelInfo() const override;

public:

	// SWidget overrides
	CRI_API virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	CRI_API virtual FVector2D ComputeDesiredSize(float) const override;
	CRI_API virtual bool ComputeVolatility() const override;

protected:

	const FAtomLevelMeterStyle* Style;

	int32 MaxColumns;

	TAttribute<FSlateColor> BackgroundColor;
	TAttribute<FSlateColor> MeterBackgroundColor;
	TAttribute<FSlateColor> MeterValueColor;
	TAttribute<FSlateColor> MeterPeakColor;

	TAttribute<TArray<FAtomLevelMeterChannelInfo>> MeterChannelInfoAttribute;

	// Solid white brush rounded into a circle (HalfHeightRadius); tinted per-draw.
	FSlateBrush DotBrush;

	// One cell (dot + number) is square; this is its side length.
	static constexpr float CellSize = 30.0f;

	// Fraction of CellSize used for the dim "off" backing circle.
	static constexpr float BackgroundDotScale = 0.62f;

	// Minimum fraction of the backing circle the foreground dot shrinks to at silence.
	static constexpr float MinForegroundDotScale = 0.2f;

	// Reserved space to the left of column 0 so its right-justified channel number has
	// room to draw without being clipped by the widget's own left edge.
	static constexpr float LeftMargin = 20.0f;

	FSlateFontInfo LabelFont;
};

#undef CRI_API
