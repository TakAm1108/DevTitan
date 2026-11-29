
#pragma once

#include "Templates/SharedPointer.h"

#include "AtomInsightsDataSource.h"
#include "Views/DashboardViewFactory.h"
#include "Providers/SoundSpatializationTraceProvider.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace AtomWidgets
{
	class SAtomSpatialVisualizer;
} // namespace AtomWidgets

namespace Atom::Insights
{
	class FSpatialVisualizerDashboardViewFactory : public FTraceDashboardViewFactoryBase, public TSharedFromThis<FSpatialVisualizerDashboardViewFactory>
	{
	public:
		CRI_API FSpatialVisualizerDashboardViewFactory();
		CRI_API virtual ~FSpatialVisualizerDashboardViewFactory();

		CRI_API virtual FName GetName() const override;
		CRI_API virtual FText GetDisplayName() const override;
		CRI_API virtual EDefaultDashboardTabStack GetDefaultTabStack() const override;
		CRI_API virtual FSlateIcon GetIcon() const override;
		CRI_API virtual TSharedRef<SWidget> MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs) override;

	private:

		void Tick(float InElapsed);
		void ProcessEntries();

		FTSTicker::FDelegateHandle TickerHandle;
		TMap<FName, uint64> UpdateIds;

		TSharedPtr<FSoundSpatializationTraceProvider> SpatializationProvider;
		TSharedPtr<AtomWidgets::SAtomSpatialVisualizer> Widget;

		// PlayOrder -> slot index in the widget's fixed-size source pool.
		TMap<uint32, int32> PlayOrderToSlot;
		int32 NextFreeSlot = 0;
		TArray<int32> FreeSlots;
	};
} // namespace

#undef CRI_API
