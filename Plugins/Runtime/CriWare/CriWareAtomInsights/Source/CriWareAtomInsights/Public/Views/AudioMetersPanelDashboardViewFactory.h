
#pragma once

#include "Views/DashboardViewFactory.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

class SHorizontalBox;
class SScrollBox;
class SWidget;

namespace Atom::Insights
{
	class SAudioMeterView;
	struct FAudioMeterInfo;

	class FAudioMetersPanelDashboardViewFactory : public IDashboardViewFactory, public TSharedFromThis<FAudioMetersPanelDashboardViewFactory>
	{
	public:
		CRI_API FAudioMetersPanelDashboardViewFactory();
		CRI_API virtual ~FAudioMetersPanelDashboardViewFactory();

		CRI_API virtual FName GetName() const override;
		CRI_API virtual FText GetDisplayName() const override;
		CRI_API virtual EDefaultDashboardTabStack GetDefaultTabStack() const override;
		CRI_API virtual FSlateIcon GetIcon() const override;
		CRI_API virtual TSharedRef<SWidget> MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs) override;

	private:
		void HandleOnAddAudioMeter(const uint32 InEntryId, const TSharedRef<FAudioMeterInfo>& InAudioMeterInfo, const FText& InName, const FSlateColor& InNameColor, bool bUseLevelMeterGrid);
		void HandleOnRemoveAudioMeter(const uint32 InEntryId);
		void HandleOnUpdateAudioMeterInfo(const uint32 InEntryId, const TSharedRef<FAudioMeterInfo>& InAudioMeterInfo, const FText& InName);

		void AddAudioMeterView(const TSharedRef<SAudioMeterView>& InAudioMeterView);

		TSharedPtr<SScrollBox> AudioMeterWidgetsScrollBox;
		TSharedPtr<SHorizontalBox> AudioMeterWidgetsContainer;
		TMap<uint32, TSharedRef<SAudioMeterView>> AudioMeterViews;
	};
} // namespace

#undef CRI_API
