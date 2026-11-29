
#pragma once

#include "Misc/OutputDevice.h"
#include "OutputLogCreationParams.h"
#include "Templates/SharedPointer.h"
#include "Textures/SlateIcon.h"
#include "UObject/NameTypes.h"
#include "Widgets/SWidget.h"

#include "Views/DashboardViewFactory.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace Atom::Insights
{
	class FLogDashboardViewFactory : public IDashboardViewFactory
	{
	public:
		CRI_API FLogDashboardViewFactory();
		CRI_API ~FLogDashboardViewFactory();

		CRI_API virtual FName GetName() const override;
		CRI_API virtual FText GetDisplayName() const override;
		CRI_API virtual EDefaultDashboardTabStack GetDefaultTabStack() const override;
		CRI_API virtual FSlateIcon GetIcon() const override;
		CRI_API virtual TSharedRef<SWidget> MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs) override;

	private:
		struct FLogCategoryCollector : public FOutputDevice
		{
			FLogCategoryCollector();
			~FLogCategoryCollector();

			FDefaultCategorySelectionMap GetCollectedCategories() const;

			virtual bool IsMemoryOnly() const override;
			virtual void Serialize(const TCHAR* InMsg, ELogVerbosity::Type Verbosity, const FName& InCategory) override;

		private:
			mutable FCriticalSection CollectionCritSec;
			FDefaultCategorySelectionMap CollectedCategories;
		};

		FLogCategoryCollector CategoryCollector;
	};
} // namespace

#undef CRI_API
