
#include "Views/OutputMeterDashboardViewFactory.h"

#include "SAtomLoudnessMeter.h"
#include "AtomLevelMeterStyle.h"
#include "AtomWidgetsStyle.h"

#include "AtomInsightsStyle.h"
#include "Views/SubmixDashboardViewFactory.h"
#include "Providers/SubmixTraceProvider.h"
#include "Messages/SubmixTraceMessages.h"

#define LOCTEXT_NAMESPACE "AtomInsights"

namespace Atom::Insights
{
	FOutputMeterDashboardViewFactory::FOutputMeterDashboardViewFactory(TSharedRef<FSubmixDashboardViewFactory> SubmixDashboard)
		: SubmixProvider(SubmixDashboard->FindProvider<const FSubmixTraceProvider>())
	{
	}

	FName FOutputMeterDashboardViewFactory::GetName() const
	{
		return "OutputMeter";
	}

	FText FOutputMeterDashboardViewFactory::GetDisplayName() const
	{
		return LOCTEXT("AtomDashboard_DashboardsOutputMeteringTab_DisplayName", "Output Metering");
	}

	EDefaultDashboardTabStack FOutputMeterDashboardViewFactory::GetDefaultTabStack() const
	{
		return EDefaultDashboardTabStack::OutputMetering;
	}

	FSlateIcon FOutputMeterDashboardViewFactory::GetIcon() const
	{
		return FSlateStyle::Get().CreateIcon("AtomInsights.Icon");
	}

	TSharedRef<SWidget> FOutputMeterDashboardViewFactory::MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs)
	{
		const FAtomLevelMeterDefaultColorStyle& WidgetStyle = AtomWidgets::FSlateStyle::Get().GetWidgetStyle<FAtomLevelMeterDefaultColorStyle>("AtomLevelMeter.DefaultColorStyle");

		return SNew(SAtomLoudnessMeter)
			.BackgroundColor(FLinearColor::Transparent)
			.MetersBackgroundColor(WidgetStyle.MeterBackgroundColor)
			.MomentaryValueColor(FLinearColor(0.87f, 0.87f, 0.87f))
			.ShortTermValueColor(FLinearColor(0.0f, 0.83f, 0.83f))
			.IntegratedValueColor(FLinearColor(0.0f, 0.85f, 0.28f))
			.TruePeakValueColor(WidgetStyle.MeterValueColor)
			.MeterPeakColor(FLinearColor::Transparent)
			.MeterClippingColor(WidgetStyle.MeterClippingColor)
			.MeterScaleColor(WidgetStyle.MeterScaleColor)
			.MeterScaleLabelColor(WidgetStyle.MeterScaleLabelColor)
			.MeterInfo_Lambda([this]() { return GetMeterInfo(); });
	}

	FAtomLoudnessMeterInfo FOutputMeterDashboardViewFactory::GetMeterInfo() const
	{
		FAtomLoudnessMeterInfo MeterInfo;

		if (SubmixProvider.IsValid())
		{
			if (const auto* RuntimeData = SubmixProvider->FindFilteredRuntimeData())
			{
				for (const auto& [SubmixID, Entry] : *RuntimeData)
				{
					if (Entry.IsValid() && Entry->IsMainSubmix())
					{
						MeterInfo.MomentaryValue = Entry->MomentaryLoudness;
						MeterInfo.ShortTermValue = Entry->ShortTermLoudness;
						MeterInfo.IntegratedValue = Entry->IntegratedLoudness;
						MeterInfo.TruePeakMeterChannelInfo.MeterValue = Entry->TruePeakMaxValueDb;
						MeterInfo.TruePeakMeterChannelInfo.PeakValue = Entry->TruePeakMaxValueDb;
						break;
					}
				}
			}
		}

		return MeterInfo;
	}
} // namespace

#undef LOCTEXT_NAMESPACE
