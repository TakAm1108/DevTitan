

#include "Views/SpatialVisualizerDashboardViewFactory.h"

#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"

#include "CriWareAtomInsightsModule.h"
#include "ICriWareAtomInsightsModule.h"
#include "AtomInsightsTraceModule.h"
#include "AtomInsightsStyle.h"
#include "AtomInsightsUtils.h"
#include "SAtomSpatialVisualizer.h"
#include "CriWareAtomInsightsSettings.h"

#define LOCTEXT_NAMESPACE "AtomInsights"

namespace Atom::Insights
{
	FSpatialVisualizerDashboardViewFactory::FSpatialVisualizerDashboardViewFactory()
	{
		TickerHandle = FTSTicker::GetCoreTicker().AddTicker(TEXT("SpatialVisualizerDashboardViewFactory"), 0.0f, [this](float DeltaTime)
			{
				Tick(DeltaTime);
				return true;
			});

		IAtomInsightsTraceModule& AtomInsightsTraceModule = FCriWareAtomInsightsModule::GetChecked().GetTraceModule();

		SpatializationProvider = MakeShared<FSoundSpatializationTraceProvider>();

		AtomInsightsTraceModule.AddTraceProvider(SpatializationProvider);

		Providers = TArray<TSharedPtr<FTraceProviderBase>>
		{
			SpatializationProvider
		};
	}

	FSpatialVisualizerDashboardViewFactory::~FSpatialVisualizerDashboardViewFactory()
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
	}

	FName FSpatialVisualizerDashboardViewFactory::GetName() const
	{
		return "SpatialVisualizer";
	}

	FText FSpatialVisualizerDashboardViewFactory::GetDisplayName() const
	{
		return LOCTEXT("AtomDashboard_SpatialTab_DisplayName", "Spatial View");
	}

	EDefaultDashboardTabStack FSpatialVisualizerDashboardViewFactory::GetDefaultTabStack() const
	{
		return EDefaultDashboardTabStack::AudioMeters;
	}

	FSlateIcon FSpatialVisualizerDashboardViewFactory::GetIcon() const
	{
		return FSlateStyle::Get().CreateIcon("AtomInsights.Icon.Viewport");
	}

	TSharedRef<SWidget> FSpatialVisualizerDashboardViewFactory::MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs)
	{
		if (!Widget.IsValid())
		{
			Widget = SNew(AtomWidgets::SAtomSpatialVisualizer)
				.ProjectionMode_Lambda([]()
				{
					const UCriWareAtomInsightsSettings* Settings = GetDefault<UCriWareAtomInsightsSettings>();
					return Settings ? Settings->SpatialVisualizerProjectionMode : ESpatialVisualizerProjectionMode::Cube;
				})
				.TrailingFactor_Lambda([]()
				{
					const UCriWareAtomInsightsSettings* Settings = GetDefault<UCriWareAtomInsightsSettings>();
					return Settings ? Settings->SpatialVisualizerTrailingFactor : 0.0f;
				})
				.OnProjectionModeChanged_Lambda([](ESpatialVisualizerProjectionMode NewMode)
				{
					if (UCriWareAtomInsightsSettings* Settings = GetMutableDefault<UCriWareAtomInsightsSettings>())
					{
						Settings->SpatialVisualizerProjectionMode = NewMode;
						Settings->SaveConfig();
					}
				});
		}

		return SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Fill)
			[
				Widget.ToSharedRef()
			];
	}

	void FSpatialVisualizerDashboardViewFactory::Tick(float InElapsed)
	{
		bool bUpdated = false;

		for (const TSharedPtr<FTraceProviderBase>& Provider : Providers)
		{
			if (!Provider.IsValid())
			{
				continue;
			}

			if (Provider->ShouldForceUpdate())
			{
				Provider->ResetShouldForceUpdate();

				bUpdated = true;
			}
			else if (const uint64* FoundCurrentUpdateId = UpdateIds.Find(Provider->GetName()))
			{
				if (*FoundCurrentUpdateId != Provider->GetLastUpdateID())
				{
					bUpdated = true;
				}
			}
			else
			{
				bUpdated = true;
			}
		}

		if (bUpdated)
		{
			ProcessEntries();

			for (const TSharedPtr<FTraceProviderBase>& Provider : Providers)
			{
				UpdateIds.FindOrAdd(Provider->GetName()) = Provider->GetLastUpdateID();
			}
		}
	}

	void FSpatialVisualizerDashboardViewFactory::ProcessEntries()
	{
		if (!Widget.IsValid() || !SpatializationProvider.IsValid())
		{
			return;
		}

		const FSoundSpatializationTraceProvider& ConstProvider = *SpatializationProvider;
		const FSoundSpatializationTraceProvider::FRuntimeData* RuntimeData = ConstProvider.FindFilteredRuntimeData();

		TSet<uint32> SeenPlayOrders;

		if (RuntimeData)
		{
			const FAtomRuntimeId AtomRuntimeID = ICriWareAtomInsightsModule::GetChecked().GetRuntimeID();

			FTransform ListenerTransform = FTransform::Identity;
			SpatializationProvider->FindListenerTransform(AtomRuntimeID, 0, ListenerTransform);

			for (const FSoundSpatializationTraceProvider::FEntryPair& Pair : *RuntimeData)
			{
				const TSharedPtr<FSoundSpatializationDashboardEntry>& Entry = Pair.Value;
				if (!Entry.IsValid() || !Entry->IsValid())
				{
					continue;
				}

				const uint32 PlayOrder = Pair.Key;
				SeenPlayOrders.Add(PlayOrder);

				int32* FoundSlot = PlayOrderToSlot.Find(PlayOrder);
				if (!FoundSlot)
				{
					if (FreeSlots.Num() > 0)
					{
						FoundSlot = &PlayOrderToSlot.Add(PlayOrder, FreeSlots.Pop());
					}
					else if (NextFreeSlot < AtomWidgets::SAtomSpatialVisualizer::MaxAudioSources)
					{
						FoundSlot = &PlayOrderToSlot.Add(PlayOrder, NextFreeSlot++);
					}
				}

				if (!FoundSlot)
				{
					continue;
				}

				// Mirrors FAtomSpatialVisualizer::Tick()'s listener-relative cube projection.
				const FVector LocalRelativePos = ListenerTransform.InverseTransformPosition(Entry->Location);
				const FVector Direction = LocalRelativePos.GetSafeNormal();
				const float DistanceMagnitude = FMath::Clamp(1.0f - Entry->DistanceAttenuation, 0.0f, 1.0f);

				const float MaxAxis = Direction.GetAbsMax();
				const FVector CubePosition = MaxAxis > 0.0f
					? FVector(Direction.Y, Direction.X, Direction.Z) / MaxAxis * DistanceMagnitude
					: FVector::ZeroVector;

				const float FinalVolume = FMath::Clamp(Entry->Volume, 0.0f, 1.0f);

				Widget->UpdateSource(*FoundSlot, CubePosition, FinalVolume);
				Widget->UpdateSourcePeak(*FoundSlot, Entry->EnvelopeValue);
				Widget->SetSourceVirtualized(*FoundSlot, Entry->bVirtualized);
				Widget->SetSourceName(*FoundSlot, Entry->Name);
				Widget->SetSourceActive(*FoundSlot, true);
			}
		}

		for (auto It = PlayOrderToSlot.CreateIterator(); It; ++It)
		{
			if (!SeenPlayOrders.Contains(It->Key))
			{
				Widget->SetSourceActive(It->Value, false);
				FreeSlots.Add(It->Value);
				It.RemoveCurrent();
			}
		}
	}
} // namespace

#undef LOCTEXT_NAMESPACE
