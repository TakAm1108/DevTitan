
#pragma once

#include "Templates/SharedPointer.h"
#include "Widgets/Input/SComboButton.h"
#include "Views/DashboardViewFactory.h"

class UAtomRackBase;
class UAtomBus;

namespace Atom::Insights
{
	class FSubmixAudioAnalyzerRack;

	// One selectable entry in the bus/device dropdown menu.
	struct FAudioAnalyzerRackBusEntry
	{
		TWeakObjectPtr<UAtomBus> Bus;
		FText DisplayName;
	};

	class FAudioAnalyzerRackDashboardViewFactory : public IDashboardViewFactory, public TSharedFromThis<FAudioAnalyzerRackDashboardViewFactory>
	{
	public:
		virtual FName GetName() const override;
		virtual FText GetDisplayName() const override;
		virtual EDefaultDashboardTabStack GetDefaultTabStack() const override;
		virtual FSlateIcon GetIcon() const override;
		virtual TSharedRef<SWidget> MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs) override;

	private:
		void HandleOnActiveAtomRuntimeChanged();

		// Iterates over the active Atom runtime's loaded racks and splits their buses into
		// DeviceBuses (Endpoint-backed outputs) and RegularBuses (plain channel-based buses).
		void RefreshAvailableBuses();

		TSharedRef<SWidget> BuildBusSelectorComboBox();
		TSharedRef<SWidget> BuildBusSelectorMenu();
		FText GetSelectedBusLabel() const;
		void HandleBusSelected(TSharedPtr<FAudioAnalyzerRackBusEntry> InEntry);

		TSharedPtr<FSubmixAudioAnalyzerRack> SubmixAudioAnalyzerRack;
		TObjectPtr<UAtomRackBase> MainSubmix;

		TArray<TSharedPtr<FAudioAnalyzerRackBusEntry>> DeviceBuses;
		TArray<TSharedPtr<FAudioAnalyzerRackBusEntry>> RegularBuses;
		TSharedPtr<FAudioAnalyzerRackBusEntry> SelectedBusEntry;
		TSharedPtr<SComboButton> BusComboButton;
	};
} // namespace
