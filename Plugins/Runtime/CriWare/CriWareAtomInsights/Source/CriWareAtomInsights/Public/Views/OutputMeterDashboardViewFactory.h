
#pragma once

#include "Views/DashboardViewFactory.h"
#include "AtomLoudnessMeterTypes.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

class SWidget;

namespace Atom::Insights
{
	class FSubmixDashboardViewFactory;
	class FSubmixTraceProvider;

	class FOutputMeterDashboardViewFactory : public IDashboardViewFactory, public TSharedFromThis<FOutputMeterDashboardViewFactory>
	{
	public:
		CRI_API FOutputMeterDashboardViewFactory(TSharedRef<FSubmixDashboardViewFactory> SubmixDashboard);
		CRI_API virtual ~FOutputMeterDashboardViewFactory() = default;

		CRI_API virtual FName GetName() const override;
		CRI_API virtual FText GetDisplayName() const override;
		CRI_API virtual EDefaultDashboardTabStack GetDefaultTabStack() const override;
		CRI_API virtual FSlateIcon GetIcon() const override;
		CRI_API virtual TSharedRef<SWidget> MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs) override;

	private:
		FAtomLoudnessMeterInfo GetMeterInfo() const;

		TSharedPtr<const FSubmixTraceProvider> SubmixProvider;
	};
} // namespace

#undef CRI_API
