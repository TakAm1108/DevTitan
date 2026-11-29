
#include "Views/SAudioMeterView.h"

#include "DSP/Dsp.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "AtomInsightsDataSource.h"
#include "AtomInsightsTypes.h"
#include "Providers/AudioMeterProvider.h"
#if WITH_ENGINE
#include "Atom/AtomUtility.h"
#endif // WITH_ENGINE

#include "SAtomLevelMeter.h"
#include "SAtomLevelMeterGrid.h"

#define LOCTEXT_NAMESPACE "AtomInsights"

namespace Atom::Insights
{
	namespace SAudioMeterViewPrivate
	{
		const TAttribute<TArray<FAtomLevelMeterChannelInfo>> CreateMeterChannelInfoAttribute(const TSharedRef<FAudioMeterInfo>& InAudioMeterInfo)
		{
			return TAttribute<TArray<FAtomLevelMeterChannelInfo>>::Create([InAudioMeterInfo]()
				{
					TArray<FAtomLevelMeterChannelInfo> MeterChannelInfo;

					const TArray<float>& EnvelopeValues = InAudioMeterInfo->EnvelopeValues;
					const TArray<float>& PeakHoldValues = InAudioMeterInfo->PeakHoldValues;

					if (!EnvelopeValues.IsEmpty())
					{
						MeterChannelInfo.Reserve(EnvelopeValues.Num());

						for (int32 Index = 0; Index < EnvelopeValues.Num(); ++Index)
						{
							const float PeakValueDb = PeakHoldValues.IsValidIndex(Index) ? ::Atom::ConvertToDecibels(PeakHoldValues[Index]) : ATOM_MIN_VOLUME_DECIBELS;
							MeterChannelInfo.Emplace(::Atom::ConvertToDecibels(EnvelopeValues[Index]), PeakValueDb, ATOM_MIN_VOLUME_DECIBELS);
						}
					}
					else
					{
						const int32 NumChannels = InAudioMeterInfo->NumChannels;

						for (int32 Index = 0; Index < NumChannels; ++Index)
						{
							MeterChannelInfo.Emplace(ATOM_MIN_VOLUME_DECIBELS, ATOM_MIN_VOLUME_DECIBELS, ATOM_MIN_VOLUME_DECIBELS);
						}
					}

					return MeterChannelInfo;
				});
		}
	}

	TSharedRef<SWidget> SAudioMeterView::BuildMeterWidget(const TSharedRef<FAudioMeterInfo>& InAudioMeterInfo, bool bInUseLevelMeterGrid)
	{
		using namespace SAudioMeterViewPrivate;

		if (bInUseLevelMeterGrid)
		{
			// SoundObject/Ambisonics rack (16-128 channels, no fixed L/R-style layout):
			// individual meter bars aren't practical, use a scrollable dot grid instead.
			TSharedRef<SAtomLevelMeterGrid> GridWidget = SAssignNew(AtomMeterWidget, SAtomLevelMeterGrid)
				.MaxColumns(10)
				.BackgroundColor(FLinearColor::Transparent)
				.MeterBackgroundColor(FAtomLevelMeterDefaultColorStyle::GetDefault().MeterBackgroundColor)
				.MeterValueColor(FAtomLevelMeterDefaultColorStyle::GetDefault().MeterValueColor)
				.MeterPeakColor(FAtomLevelMeterDefaultColorStyle::GetDefault().MeterPeakColor)
				.MeterChannelInfo(CreateMeterChannelInfoAttribute(InAudioMeterInfo));

			return SNew(SScrollBox)
				.Orientation(Orient_Vertical)
				+ SScrollBox::Slot()
				[
					GridWidget
				];
		}

		return SAssignNew(AtomMeterWidget, SAtomLevelMeter)
			.Orientation(EOrientation::Orient_Vertical)
			.BackgroundColor(FLinearColor::Transparent)
			.MeterBackgroundColor(FAtomLevelMeterDefaultColorStyle::GetDefault().MeterBackgroundColor)
			.MeterValueColor(FAtomLevelMeterDefaultColorStyle::GetDefault().MeterValueColor)
			.MeterPeakColor(FAtomLevelMeterDefaultColorStyle::GetDefault().MeterPeakColor)
			.MeterClippingColor(FAtomLevelMeterDefaultColorStyle::GetDefault().MeterClippingColor)
			.MeterScaleColor(FAtomLevelMeterDefaultColorStyle::GetDefault().MeterScaleColor)
			.MeterScaleLabelColor(FAtomLevelMeterDefaultColorStyle::GetDefault().MeterScaleLabelColor)
			.MeterChannelInfo(CreateMeterChannelInfoAttribute(InAudioMeterInfo));
	}

	void SAudioMeterView::Construct(const SAudioMeterView::FArguments& InArgs, const TSharedRef<FAudioMeterInfo>& InAudioMeterInfo, bool bInUseLevelMeterGrid)
	{
		NameText = InArgs._NameText;
		bUsingLevelMeterGrid = bInUseLevelMeterGrid;

		ChildSlot
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			[
				SNew(SVerticalBox)
				.Clipping(EWidgetClipping::ClipToBounds)
				// Height padding
				+ SVerticalBox::Slot()
				.FillHeight(0.05)
				[
					SNew(SBox)
				]
				// Audio Meter container
				+ SVerticalBox::Slot()
				.FillHeight(0.8)
				[
					// Audio Meter
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Fill)
					[
						BuildMeterWidget(InAudioMeterInfo, bInUseLevelMeterGrid)
					]
				]
				// Height padding
				+ SVerticalBox::Slot()
				.FillHeight(0.025)
				[
					SNew(SBox)
				]
				// Audio meter name label
				+ SVerticalBox::Slot()
				.FillHeight(0.1)
				[
					SNew(STextBlock)
					.Text_Lambda([this]()
					{
						return NameText;
					})
					.Justification(ETextJustify::Center)
					.ColorAndOpacity(InArgs._NameTextColor)
				]
				// Height padding
				+ SVerticalBox::Slot()
				.FillHeight(0.025)
				[
					SNew(SBox)
				]
			]
		];
	}

	void SAudioMeterView::SetAudioMeterChannelInfo(const TSharedRef<FAudioMeterInfo>& InAudioMeterInfo)
	{
		using namespace SAudioMeterViewPrivate;

		AtomMeterWidget->SetMeterChannelInfo(CreateMeterChannelInfoAttribute(InAudioMeterInfo));
	}

	void SAudioMeterView::SetName(const FText& InName)
	{
		NameText = InName;
	}
} // namespace

#undef LOCTEXT_NAMESPACE
