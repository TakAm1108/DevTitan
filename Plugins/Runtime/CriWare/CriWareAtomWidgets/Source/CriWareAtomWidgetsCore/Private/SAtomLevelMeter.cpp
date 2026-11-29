
#include "SAtomLevelMeter.h"

#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/SlateRenderer.h"

namespace
{
	enum class EAtomSpeaker : uint8
	{
		FrontLeft,
		FrontRight,
		FrontCenter,
		LowFrequency,
		SurroundLeft,
		SurroundRight,
		SurroundBackLeft,
		SurroundBackRight,
		TopFrontLeft,
		TopFrontRight,
		TopRearLeft,
		TopRearRight,
		BottomFrontLeft,
		BottomFrontRight,
		BottomRearLeft,
		BottomRearRight,
		Count,
		Unknown,
		DefaultChannel = FrontLeft
	};

	const TCHAR* ToAbbreviatedString(EAtomSpeaker InSpeaker)
	{
		switch (InSpeaker)
		{
		case EAtomSpeaker::FrontLeft:			return TEXT("FL");
		case EAtomSpeaker::FrontRight:			return TEXT("FR");
		case EAtomSpeaker::FrontCenter:			return TEXT("FC");
		case EAtomSpeaker::LowFrequency:		return TEXT("LFE");
		case EAtomSpeaker::SurroundLeft:		return TEXT("SL");
		case EAtomSpeaker::SurroundRight:		return TEXT("SR");
		case EAtomSpeaker::SurroundBackLeft:	return TEXT("SBL");
		case EAtomSpeaker::SurroundBackRight:	return TEXT("SBR");
		case EAtomSpeaker::TopFrontLeft:		return TEXT("TFL");
		case EAtomSpeaker::TopFrontRight:		return TEXT("TFR");
		case EAtomSpeaker::TopRearLeft:			return TEXT("TRL");
		case EAtomSpeaker::TopRearRight:		return TEXT("TRR");
		case EAtomSpeaker::BottomFrontLeft:		return TEXT("BFL");
		case EAtomSpeaker::BottomFrontRight:	return TEXT("BFR");
		case EAtomSpeaker::BottomRearLeft:		return TEXT("BRL");
		case EAtomSpeaker::BottomRearRight:		return TEXT("BRR");
		case EAtomSpeaker::Unknown:				return TEXT("Unknown");

		default:
			return TEXT("UNSUPPORTED");
		}
	}
}

SAtomLevelMeter::SAtomLevelMeter()
{
}

void SAtomLevelMeter::Construct(const SAtomLevelMeter::FArguments& InArgs)
{
	check(InArgs._Style);

	Orientation = InArgs._Orientation;

	BackgroundColor = InArgs._BackgroundColor;
	MeterBackgroundColor = InArgs._MeterBackgroundColor;
	MeterValueColor = InArgs._MeterValueColor;
	MeterPeakColor = InArgs._MeterPeakColor;
	MeterScaleColor = InArgs._MeterScaleColor;
	MeterScaleLabelColor = InArgs._MeterScaleLabelColor;
	MeterClippingColor = InArgs._MeterClippingColor;

	Style = InArgs._Style;

	MeterChannelInfoAttribute = InArgs._MeterChannelInfo;
	ShowChannelName = InArgs._ShowChannelName;
}

int32 SAtomLevelMeter::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	// we draw the slider like a horizontal slider regardless of the orientation, and apply a render transform to make it display correctly.
	// However, the AllottedGeometry is computed as it will be rendered, so we have to use the "horizontal orientation" when doing drawing computations.
	const float AllottedWidth = Orientation == Orient_Horizontal ? AllottedGeometry.GetLocalSize().X : AllottedGeometry.GetLocalSize().Y;
	const float AllottedHeight = Orientation == Orient_Horizontal ? AllottedGeometry.GetLocalSize().Y : AllottedGeometry.GetLocalSize().X;

	FGeometry MeterGeometry = AllottedGeometry;

	// rotate the slider 90deg if it's vertical. The 0 side goes on the bottom, the 1 side on the top.
	if (Orientation == Orient_Vertical)
	{
		// Do this by translating along -X by the width of the geometry, then rotating 90 degrees CCW (left-hand coords)
		FSlateRenderTransform SlateRenderTransform = TransformCast<FSlateRenderTransform>(Concatenate(Inverse(FVector2D(AllottedWidth, 0)), FQuat2D(FMath::DegreesToRadians(-90.0f))));
		// create a child geometry matching this one, but with the render transform.
		MeterGeometry = AllottedGeometry.MakeChild(
			FVector2D(AllottedWidth, AllottedHeight),
			FSlateLayoutTransform(),
			SlateRenderTransform, FVector2D::ZeroVector);
	}
 
 	// We clamp to make sure that the slider cannot go out of the slider Length.
 	int32 DecibelsPerHash = Style->DecibelsPerHash;
 
 	int32 MinValueDb = FMath::Min((int32)Style->ValueRangeDb.X, (int32)Style->ValueRangeDb.Y);
 	int32 MaxValueDb = FMath::Max((int32)Style->ValueRangeDb.Y, (int32)Style->ValueRangeDb.Y);
 
 	// Snap the min/max values to the nearest hash 
 	MaxValueDb -= MaxValueDb % DecibelsPerHash;
 	MinValueDb -= MinValueDb % DecibelsPerHash;
 
 	float ValueDeltaDb = MaxValueDb - MinValueDb;

	// Draw the background image
	{
		FVector2D BackgroundImageTopLeft = FVector2D(0.0f, 0.0f);
		FVector2D BackgroundImageSize = FVector2D(AllottedWidth, AllottedHeight);

		// Draw background image
		FSlateDrawElement::MakeBox(
			OutDrawElements,
			LayerId,
			MeterGeometry.ToPaintGeometry(BackgroundImageSize, FSlateLayoutTransform(BackgroundImageTopLeft)),
			&Style->MeterBackgroundImage,
			ESlateDrawEffect::None,
			Style->BackgroundImage.GetTint(InWidgetStyle) * BackgroundColor.Get().GetColor(InWidgetStyle) * InWidgetStyle.GetColorAndOpacityTint()
		);

	}
 	++LayerId;

	float ScaleOffset = 0.0f;
	if (Style->bShowScale && Style->bScaleSide)
	{
		 ScaleOffset = GetScaleHeight();
	}

	TArray<FAtomLevelMeterChannelInfo> ChannelInfos = MeterChannelInfoAttribute.Get();
	int32 NumChannels = ChannelInfos.Num();

	const float ChannelLabelHeight = GetChannelLabelHeight();

	// Pre-rotation Y is the channel-stacking axis (it ends up as final screen Y in horizontal
	// orientation, final screen X in vertical orientation). In horizontal orientation "below
	// the bar" means extra room along this axis, so grow the per-channel pitch.
	const float RowPitch = Style->MeterSize.Y + Style->MeterPadding.Y + (Orientation == Orient_Horizontal ? ChannelLabelHeight : 0.0f);

	// Pre-rotation X is always the dB-value axis. In vertical orientation "below the bar" means
	// the low/silent end of THAT axis (which ends up at the bottom of the screen after
	// rotation), so reserve room there instead by shrinking the usable value range.
	const float ValueAxisStartMargin = (Orientation == Orient_Vertical) ? ChannelLabelHeight : 0.0f;
	const float ValueAxisStart = Style->MeterPadding.X + ValueAxisStartMargin;
	const float ValueAxisLength = AllottedWidth - 2.0f * Style->MeterPadding.X - ValueAxisStartMargin;

	// Draw the meter backgrounds
	for (int32 ChannelIndex = 0; ChannelIndex < NumChannels; ++ChannelIndex)
	{
		FVector2D MeterBackgroundTopLeft = FVector2D(ValueAxisStart, Style->MeterPadding.Y + ScaleOffset + ChannelIndex * RowPitch);
		FVector2D MeterBackgroundSize = FVector2D(ValueAxisLength, Style->MeterSize.Y);

 		FSlateDrawElement::MakeBox(
			OutDrawElements,
			LayerId,
			MeterGeometry.ToPaintGeometry(MeterBackgroundSize, FSlateLayoutTransform(MeterBackgroundTopLeft)),
			&Style->MeterBackgroundImage,
			ESlateDrawEffect::None,
			Style->MeterBackgroundImage.GetTint(InWidgetStyle) * MeterBackgroundColor.Get().GetColor(InWidgetStyle) * InWidgetStyle.GetColorAndOpacityTint()
		);
	}

	++LayerId;

	// Draw the meter value
	for (int32 ChannelIndex = 0; ChannelIndex < NumChannels; ++ChannelIndex)
	{
		float ChannelMeterValueDb = ChannelInfos[ChannelIndex].MeterValue;
		float ChannelMeterValue = FMath::Clamp((ChannelMeterValueDb - MinValueDb) / ValueDeltaDb, 0.0f, 1.0f);

		FVector2D MeterValueTopLeft = FVector2D(ValueAxisStart,
												Style->MeterPadding.Y + ScaleOffset + Style->MeterValuePadding + ChannelIndex * RowPitch);

		FVector2D MeterValueSize = FVector2D(ChannelMeterValue * ValueAxisLength,
										     Style->MeterSize.Y - 2.0f * Style->MeterValuePadding);
 
		FSlateDrawElement::MakeBox(
			OutDrawElements,
			LayerId,
			MeterGeometry.ToPaintGeometry(MeterValueSize, FSlateLayoutTransform(MeterValueTopLeft)),
			&Style->MeterValueImage,
			ESlateDrawEffect::None,
			Style->MeterValueImage.GetTint(InWidgetStyle) * MeterValueColor.Get().GetColor(InWidgetStyle) * InWidgetStyle.GetColorAndOpacityTint()
		);
	}

	++LayerId;

	// Draw the meter peak value
	for (int32 ChannelIndex = 0; ChannelIndex < NumChannels; ++ChannelIndex)
	{	
		float ChannelPeakValueDb = ChannelInfos[ChannelIndex].PeakValue;
		float ChannelPeakValue = FMath::Clamp((ChannelPeakValueDb - MinValueDb) / ValueDeltaDb, 0.0f, 1.0f);

		float PeakPixel = ChannelPeakValue * ValueAxisLength;

		FVector2D MeterPeakValueTopLeft = FVector2D(ValueAxisStart + PeakPixel - 0.5f * Style->PeakValueWidth,
													Style->MeterPadding.Y + ScaleOffset + Style->MeterValuePadding + ChannelIndex * RowPitch);
		
		FVector2D MeterPeakValueSize = FVector2D(Style->PeakValueWidth, 
												 Style->MeterSize.Y - 2.0f * Style->MeterValuePadding);

		FSlateDrawElement::MakeBox(
			OutDrawElements,
			LayerId,
			MeterGeometry.ToPaintGeometry(MeterPeakValueSize, FSlateLayoutTransform(MeterPeakValueTopLeft)),
			&Style->MeterPeakImage,
			ESlateDrawEffect::None,
			Style->MeterPeakImage.GetTint(InWidgetStyle) * MeterPeakColor.Get().GetColor(InWidgetStyle) * InWidgetStyle.GetColorAndOpacityTint()
		);
	}
	
	++LayerId;

	// Draw the channel name (FL, FR, FC, LFE, SL, SR, ...), derived from the channel's index into
	// EAtomSpeaker, below each channel's bar, centered on it.
	if (ShowChannelName.Get())
	{
		const TSharedRef<FSlateFontMeasure> FontMeasureService = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const FSlateFontInfo ChannelLabelFont = GetChannelLabelFont();

		for (int32 ChannelIndex = 0; ChannelIndex < NumChannels; ++ChannelIndex)
		{
			const FText ChannelNameText = FText::FromString(ToAbbreviatedString((EAtomSpeaker)ChannelIndex));
			const FVector2D ChannelNameSize = FontMeasureService->Measure(ChannelNameText.ToString(), ChannelLabelFont);

			// Center of this channel's bar along the channel axis (pre-rotation Y).
			const float BarCenterY = Style->MeterPadding.Y + ScaleOffset + ChannelIndex * RowPitch + 0.5f * Style->MeterSize.Y;

			if (Orientation == Orient_Vertical)
			{
				// "Below the bar" here means the low/silent end of the dB axis (pre-rotation X,
				// which becomes the bottom of the screen), in the margin reserved by
				// ValueAxisStartMargin. Center the label on the channel axis (pre-rotation Y) by
				// offsetting by half its rotated footprint (its natural width, ChannelNameSize.X).
				FVector2D LabelTopLeft;
				LabelTopLeft.X = Style->MeterPadding.X + 0.5f * ChannelNameSize.Y;
				LabelTopLeft.Y = BarCenterY - 0.5f * ChannelNameSize.X;

				// Undo the rotation so the label reads upright, same trick as the dB scale labels.
				FSlateRenderTransform RotationTransform = FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(90.0f)));
				FSlateLayoutTransform ChildLayoutTransform(1.0f, TransformPoint(1.0f, LabelTopLeft));

				FGeometry TextGeometry = MeterGeometry.MakeChild(
					ChannelNameSize,
					ChildLayoutTransform,
					RotationTransform,
					FVector2D(0.0f, 0.0f)
				);

				FSlateDrawElement::MakeText(
					OutDrawElements,
					LayerId,
					TextGeometry.ToOffsetPaintGeometry(FVector2D(0.0f, 0.0f)),
					ChannelNameText,
					ChannelLabelFont,
					ESlateDrawEffect::None,
					MeterScaleLabelColor.Get().GetColor(InWidgetStyle) * InWidgetStyle.GetColorAndOpacityTint()
				);
			}
			else
			{
				// Below the bar means further down the channel axis (pre-rotation Y, which is
				// also final screen Y in this orientation), in the room reserved by RowPitch.
				const float RowLabelY = Style->MeterPadding.Y + ScaleOffset + ChannelIndex * RowPitch + Style->MeterSize.Y + 1.0f;
				const FVector2D ChannelNameTopLeft(ValueAxisStart + 0.5f * ValueAxisLength - 0.5f * ChannelNameSize.X, RowLabelY);

				FSlateDrawElement::MakeText(
					OutDrawElements,
					LayerId,
					MeterGeometry.ToPaintGeometry(ChannelNameSize, FSlateLayoutTransform(ChannelNameTopLeft)),
					ChannelNameText,
					ChannelLabelFont,
					ESlateDrawEffect::None,
					MeterScaleLabelColor.Get().GetColor(InWidgetStyle) * InWidgetStyle.GetColorAndOpacityTint()
				);
			}
		}
	}

	++LayerId;

	// Draw the scale hash
	if (Style->bShowScale)
	{

		float ScaleHashHalfWidth = 0.5f * Style->ScaleHashWidth;
		FVector2D HashSize = FVector2D(Style->ScaleHashWidth, Style->ScaleHashHeight);

		const TSharedRef<FSlateFontMeasure> FontMeasureService = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

		// Measure the min value label size so we can right-justify if needed
		FVector2D MinValueLabelSize = FontMeasureService->Measure(FString::FromInt(MinValueDb), Style->Font);

		// Get the size of the negative sign to use to offset the label text in horizontal mode
		FVector2D NegativeSignSize = FVector2D::ZeroVector;
		if (Orientation == Orient_Horizontal)
		{
			NegativeSignSize = FontMeasureService->Measure(TEXT("-"), Style->Font);
		}

		int32 ValueDelta = MaxValueDb - MinValueDb;
		int32 CurrentHashValue = MaxValueDb;
		while (CurrentHashValue >= MinValueDb)
		{
			// Get the fractional value for hash mark
			const float CurrentHashMeterValuePercent = FMath::Clamp(((float)CurrentHashValue - (float)MinValueDb) / ValueDelta, 0.0f, 1.0f);

			// Draw hash
			float HashPixelCenter = CurrentHashMeterValuePercent * ValueAxisLength;

			FVector2D HashTopLeft;
			HashTopLeft.X = ValueAxisStart + HashPixelCenter - ScaleHashHalfWidth;
			if (Style->bScaleSide)
			{
				HashTopLeft.Y = Style->MeterPadding.Y + ScaleOffset - Style->ScaleHashOffset - Style->ScaleHashHeight;
			}
			else
			{
				HashTopLeft.Y = RowPitch * NumChannels + Style->ScaleHashOffset;
			}

			FSlateDrawElement::MakeBox(
				OutDrawElements,
				LayerId,
				MeterGeometry.ToPaintGeometry(HashSize, FSlateLayoutTransform(HashTopLeft)),
				&Style->MeterPeakImage,
				ESlateDrawEffect::None,
				MeterScaleColor.Get().GetColor(InWidgetStyle) * InWidgetStyle.GetColorAndOpacityTint()
			);
		
			FString LabelString = FString::FromInt(CurrentHashValue);

			bool bIsNegative = (CurrentHashValue < 0);

			FVector2D LabelSize; 
			if (Orientation == Orient_Horizontal && bIsNegative)
			{
				// We want to center the text on just the positive portion of the number
				FString LabelStringPositive = FString::FromInt(FMath::Abs(CurrentHashValue));
				LabelSize = FontMeasureService->Measure(LabelStringPositive, Style->Font);
			}
			else
			{
				LabelSize = FontMeasureService->Measure(LabelString, Style->Font);
			}
			
			FText LabelText = FText::FromString(LabelString);

			FGeometry TextGeometry = MeterGeometry;
			if (Orientation == Orient_Vertical)
			{
				FVector2D LabelTopLeft;
				
				LabelTopLeft.X = ValueAxisStart + HashPixelCenter + 0.5f * LabelSize.Y;

				if (Style->bScaleSide)
				{
					LabelTopLeft.Y = Style->MeterPadding.Y - 2.0f + (MinValueLabelSize.X - LabelSize.X);
				}
				else
				{
					LabelTopLeft.Y = RowPitch * NumChannels + Style->ScaleHashOffset + Style->ScaleHashHeight + 2.0f;
				}
				
				// Undo the rotation for vertical right before we do the rendering of the scale value 
				FSlateRenderTransform RotationTransform = FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(90.0f)));

				FSlateLayoutTransform ChildLayoutTransform(1.0f, TransformPoint(1.0f, LabelTopLeft));

				TextGeometry = MeterGeometry.MakeChild(
					LabelSize,
					ChildLayoutTransform,
					RotationTransform,
					FVector2D(0.0f, 0.0f)
				);

				FSlateDrawElement::MakeText(
					OutDrawElements,
					LayerId,
					TextGeometry.ToOffsetPaintGeometry(FVector2D(0.0f, 0.0f)),
					LabelText,
					Style->Font,
					ESlateDrawEffect::None,
					MeterScaleLabelColor.Get().GetColor(InWidgetStyle)* InWidgetStyle.GetColorAndOpacityTint()
				);
			}
			else
			{
				FVector2D LabelTopLeft;

				// Center it based off the positive value width, then subtract from there the size of the negative sign
				LabelTopLeft.X = ValueAxisStart + HashPixelCenter - 0.5f * LabelSize.X;
				if (bIsNegative)
				{
					LabelTopLeft.X -= NegativeSignSize.X;
				}

				if (Style->bScaleSide)
				{
					LabelTopLeft.Y = Style->MeterPadding.Y + ScaleOffset - LabelSize.Y - Style->ScaleHashOffset - Style->ScaleHashHeight;
				}
				else
				{
					LabelTopLeft.Y = RowPitch * NumChannels + Style->ScaleHashOffset + Style->ScaleHashHeight + 2.0f;
				}

				// Draw text label
				FSlateDrawElement::MakeText(
					OutDrawElements,
					LayerId,
					TextGeometry.ToOffsetPaintGeometry(LabelTopLeft),
					LabelText,
					Style->Font,
					ESlateDrawEffect::None,
					MeterScaleLabelColor.Get().GetColor(InWidgetStyle) * InWidgetStyle.GetColorAndOpacityTint()
				);

			}

			CurrentHashValue -= Style->DecibelsPerHash;
		}
	}

	return LayerId;
}

float SAtomLevelMeter::GetScaleHeight() const
{
	const TSharedRef<FSlateFontMeasure> FontMeasureService = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	FVector2D LabelSize = FontMeasureService->Measure(FString::FromInt(-60), Style->Font);

	float ScaleHeight = Style->ScaleHashHeight + Style->ScaleHashOffset;
	if (Orientation == Orient_Vertical)
	{
		return ScaleHeight + LabelSize.X;
	}
	return ScaleHeight + LabelSize.Y;
}

FSlateFontInfo SAtomLevelMeter::GetChannelLabelFont() const
{
	FSlateFontInfo ChannelLabelFont = Style->Font;
	ChannelLabelFont.Size += 2;
	return ChannelLabelFont;
}

float SAtomLevelMeter::GetChannelLabelHeight() const
{
	if (!ShowChannelName.Get())
	{
		return 0.0f;
	}

	const TSharedRef<FSlateFontMeasure> FontMeasureService = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	// "SBL" is one of the widest three-letter abbreviations used by ToAbbreviatedString.
	const FVector2D LabelSize = FontMeasureService->Measure(TEXT("SBL"), GetChannelLabelFont());

	const float Margin = 1.0f;
	if (Orientation == Orient_Vertical)
	{
		return LabelSize.X + Margin;
	}
	return LabelSize.Y + Margin;
}

FVector2D SAtomLevelMeter::ComputeDesiredSize(float) const
{
	static const FVector2D SAtomLevelMeterDesiredSize(50.0f, 50.0f);

	if (Style == nullptr)
	{
		return SAtomLevelMeterDesiredSize;
	}

	TArray<FAtomLevelMeterChannelInfo> ChannelInfo = MeterChannelInfoAttribute.Get();
	int32 NumChannels = FMath::Max(ChannelInfo.Num(), 1);

	const float ChannelLabelHeight = GetChannelLabelHeight();
	const float RowPitch = Style->MeterSize.Y + Style->MeterPadding.Y + (Orientation == Orient_Horizontal ? ChannelLabelHeight : 0.0f);
	const float ValueAxisStartMargin = (Orientation == Orient_Vertical) ? ChannelLabelHeight : 0.0f;

	FVector2D Size = FVector2D(Style->MeterSize.X + ValueAxisStartMargin, RowPitch * NumChannels);

	// Add the end padding
	Size.X += Style->MeterPadding.X;
	Size.Y += Style->MeterPadding.Y;

	// Add the width for the scale if it's been set to show
	if (Style->bShowScale)
	{
		Size.Y += GetScaleHeight();
	}

	// The thickness is going to be the thickness plus the scale image width
	if (Orientation == Orient_Vertical)
	{
		return FVector2D(Size.Y, Size.X);
	}

	return Size; 
}

bool SAtomLevelMeter::ComputeVolatility() const
{
	return true; 
}

void SAtomLevelMeter::SetMeterChannelInfo(const TAttribute<TArray<FAtomLevelMeterChannelInfo>>& InMeterChannelInfo)
{
	SetAttribute(MeterChannelInfoAttribute, InMeterChannelInfo, EInvalidateWidgetReason::Paint);
}

TArray<FAtomLevelMeterChannelInfo> SAtomLevelMeter::GetMeterChannelInfo() const
{
	return MeterChannelInfoAttribute.Get();
}

void SAtomLevelMeter::SetOrientation(EOrientation InOrientation)
{
	if (Orientation != InOrientation)
	{
		Orientation = InOrientation;
		Invalidate(EInvalidateWidgetReason::Layout);
	}
}

void SAtomLevelMeter::SetBackgroundColor(FSlateColor InBackgroundColor)
{
	SetAttribute(BackgroundColor, TAttribute<FSlateColor>(InBackgroundColor), EInvalidateWidgetReason::Paint);
}

void SAtomLevelMeter::SetMeterBackgroundColor(FSlateColor InMeterBackgroundColor)
{
	SetAttribute(MeterBackgroundColor, TAttribute<FSlateColor>(InMeterBackgroundColor), EInvalidateWidgetReason::Paint);
}

void SAtomLevelMeter::SetMeterValueColor(FSlateColor InMeterValueColor)
{
	SetAttribute(MeterValueColor, TAttribute<FSlateColor>(InMeterValueColor), EInvalidateWidgetReason::Paint);
}

void SAtomLevelMeter::SetMeterPeakColor(FSlateColor InMeterPeakColor)
{
	SetAttribute(MeterPeakColor, TAttribute<FSlateColor>(InMeterPeakColor), EInvalidateWidgetReason::Paint);
}

void SAtomLevelMeter::SetMeterClippingColor(FSlateColor InMeterClippingColor)
{
	SetAttribute(MeterClippingColor, TAttribute<FSlateColor>(InMeterClippingColor), EInvalidateWidgetReason::Paint);
}

void SAtomLevelMeter::SetMeterScaleColor(FSlateColor InMeterScaleColor)
{
	SetAttribute(MeterScaleColor, TAttribute<FSlateColor>(InMeterScaleColor), EInvalidateWidgetReason::Paint);
}

void SAtomLevelMeter::SetMeterScaleLabelColor(FSlateColor InMeterScaleLabelColor)
{
	SetAttribute(MeterScaleLabelColor, TAttribute<FSlateColor>(InMeterScaleLabelColor), EInvalidateWidgetReason::Paint);
}
