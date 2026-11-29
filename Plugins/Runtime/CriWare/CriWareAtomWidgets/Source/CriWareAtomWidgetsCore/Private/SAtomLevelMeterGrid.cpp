// Copyright Epic Games, Inc. All Rights Reserved.

#include "SAtomLevelMeterGrid.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

SAtomLevelMeterGrid::SAtomLevelMeterGrid()
{
}

void SAtomLevelMeterGrid::Construct(const SAtomLevelMeterGrid::FArguments& InArgs)
{
	check(InArgs._Style);

	MaxColumns = FMath::Max(1, InArgs._MaxColumns);

	BackgroundColor = InArgs._BackgroundColor;
	MeterBackgroundColor = InArgs._MeterBackgroundColor;
	MeterValueColor = InArgs._MeterValueColor;
	MeterPeakColor = InArgs._MeterPeakColor;

	Style = InArgs._Style;

	MeterChannelInfoAttribute = InArgs._MeterChannelInfo;

	// Solid white brush rounded into a perfect circle regardless of the size drawn at.
	DotBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	DotBrush.TintColor = FLinearColor::White;
	DotBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	DotBrush.OutlineSettings.Width = 0.0f;

	// Match SAtomLevelMeter's channel label size (its own font size + 2).
	LabelFont = Style->Font.Size > 0 ? Style->Font : FCoreStyle::GetDefaultFontStyle("Regular", 9);
	LabelFont.Size += 2;
}

void SAtomLevelMeterGrid::SetMeterChannelInfo(const TAttribute<TArray<FAtomLevelMeterChannelInfo>>& InMeterChannelInfo)
{
	MeterChannelInfoAttribute = InMeterChannelInfo;
	Invalidate(EInvalidateWidgetReason::Paint);
}

TArray<FAtomLevelMeterChannelInfo> SAtomLevelMeterGrid::GetMeterChannelInfo() const
{
	return MeterChannelInfoAttribute.Get();
}

int32 SAtomLevelMeterGrid::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const TArray<FAtomLevelMeterChannelInfo> ChannelInfos = MeterChannelInfoAttribute.Get();
	const int32 NumChannels = ChannelInfos.Num();

	if (NumChannels <= 0)
	{
		return LayerId;
	}

	const int32 NumColumns = FMath::Min(MaxColumns, NumChannels);

	const int32 MinValueDb = FMath::Min((int32)Style->ValueRangeDb.X, (int32)Style->ValueRangeDb.Y);
	const int32 MaxValueDb = FMath::Max((int32)Style->ValueRangeDb.X, (int32)Style->ValueRangeDb.Y);
	const float ValueDeltaDb = FMath::Max((float)(MaxValueDb - MinValueDb), 1.0f);

	const FLinearColor BackgroundColorValue = MeterBackgroundColor.Get().GetColor(InWidgetStyle);
	const FLinearColor ValueColorValue = MeterValueColor.Get().GetColor(InWidgetStyle);
	const FLinearColor PeakColorValue = MeterPeakColor.Get().GetColor(InWidgetStyle);

	TArray<FVector2D> RingPoints;
	RingPoints.Reserve(21);

	const TSharedRef<FSlateFontMeasure> FontMeasureService = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	for (int32 ChannelIndex = 0; ChannelIndex < NumChannels; ++ChannelIndex)
	{
		const int32 Row = ChannelIndex / NumColumns;
		const int32 Col = ChannelIndex % NumColumns;

		const FVector2D CellTopLeft(LeftMargin + Col * CellSize, Row * CellSize);
		const FVector2D CellCenter = CellTopLeft + FVector2D(CellSize * 0.5f, CellSize * 0.5f);

		// 1) Dim "off" backing circle, always drawn so an idle channel still reads as a slot.
		const float BackgroundDotSize = CellSize * BackgroundDotScale;
		FSlateDrawElement::MakeBox(
			OutDrawElements,
			LayerId,
			AllottedGeometry.ToPaintGeometry(FVector2D(BackgroundDotSize, BackgroundDotSize),
				FSlateLayoutTransform(CellCenter - FVector2D(BackgroundDotSize * 0.5f, BackgroundDotSize * 0.5f))),
			&DotBrush,
			ESlateDrawEffect::None,
			BackgroundColorValue);

		// 2) Foreground dot: grows/shrinks with the channel's current level.
		const float ValueDb = ChannelInfos[ChannelIndex].MeterValue;
		const float NormalizedValue = FMath::Clamp((ValueDb - MinValueDb) / ValueDeltaDb, 0.0f, 1.0f);
		const float ForegroundDotSize = BackgroundDotSize * FMath::Lerp(MinForegroundDotScale, 1.0f, NormalizedValue);

		FSlateDrawElement::MakeBox(
			OutDrawElements,
			LayerId + 1,
			AllottedGeometry.ToPaintGeometry(FVector2D(ForegroundDotSize, ForegroundDotSize),
				FSlateLayoutTransform(CellCenter - FVector2D(ForegroundDotSize * 0.5f, ForegroundDotSize * 0.5f))),
			&DotBrush,
			ESlateDrawEffect::None,
			ValueColorValue);

		// 3) Held-peak ring: same shape language as the dot, marking the highest recent level.
		const float PeakDb = ChannelInfos[ChannelIndex].PeakValue;
		const float NormalizedPeak = FMath::Clamp((PeakDb - MinValueDb) / ValueDeltaDb, 0.0f, 1.0f);
		if (NormalizedPeak > 0.0f)
		{
			const float PeakRingRadius = 0.5f * BackgroundDotSize * FMath::Lerp(MinForegroundDotScale, 1.0f, NormalizedPeak);

			RingPoints.Reset();
			for (int32 SegmentIndex = 0; SegmentIndex <= 20; ++SegmentIndex)
			{
				const float Angle = (2.0f * PI) * ((float)SegmentIndex / 20.0f);
				RingPoints.Add(CellCenter + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * PeakRingRadius);
			}

			FSlateDrawElement::MakeLines(
				OutDrawElements,
				LayerId + 2,
				AllottedGeometry.ToPaintGeometry(),
				RingPoints,
				ESlateDrawEffect::None,
				PeakColorValue,
				true,
				1.0f);
		}

		// 4) Channel number, right-justified against the dot's own left edge, so "1" and
		// "21" line up without ever overlapping the pastille. LeftMargin on the whole grid
		// (see ComputeDesiredSize) guarantees column 0 has room for this without clipping.
		const FText LabelText = FText::AsNumber(ChannelIndex + 1);
		const FVector2D LabelTextSize = FontMeasureService->Measure(LabelText.ToString(), LabelFont);
		const float DotLeftEdge = CellCenter.X - BackgroundDotSize * 0.5f;
		const float LabelPosX = DotLeftEdge - LabelTextSize.X;
		const FVector2D LabelPos(LabelPosX, CellTopLeft.Y + CellSize - 14.0f);
		FSlateDrawElement::MakeText(
			OutDrawElements,
			LayerId + 3,
			AllottedGeometry.ToPaintGeometry(LabelTextSize, FSlateLayoutTransform(LabelPos)),
			LabelText,
			LabelFont,
			ESlateDrawEffect::None,
			FLinearColor(1.0f, 1.0f, 1.0f, 0.6f));
	}

	return LayerId + 4;
}

FVector2D SAtomLevelMeterGrid::ComputeDesiredSize(float) const
{
	const int32 NumChannels = MeterChannelInfoAttribute.Get().Num();
	if (NumChannels <= 0)
	{
		return FVector2D(CellSize, CellSize);
	}

	const int32 NumColumns = FMath::Min(MaxColumns, NumChannels);
	const int32 NumRows = FMath::DivideAndRoundUp(NumChannels, NumColumns);

	return FVector2D(LeftMargin + NumColumns * CellSize, NumRows * CellSize);
}

bool SAtomLevelMeterGrid::ComputeVolatility() const
{
	return true;
}
