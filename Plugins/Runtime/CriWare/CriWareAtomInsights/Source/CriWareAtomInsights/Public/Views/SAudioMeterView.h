
#pragma once

#include "Internationalization/Text.h"
#include "Widgets/SCompoundWidget.h"

class SAtomLevelMeterBase;

namespace Atom::Insights
{
	struct FAudioMeterInfo;

	class SAudioMeterView : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SAudioMeterView)
			: _NameText(FText::GetEmpty())
			, _NameTextColor(FSlateColor(FColor::White))
		{}
			SLATE_ARGUMENT(FText, NameText)
			SLATE_ARGUMENT(FSlateColor, NameTextColor)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs, const TSharedRef<FAudioMeterInfo>& InAudioMeterInfo, bool bInUseLevelMeterGrid);

		void SetAudioMeterChannelInfo(const TSharedRef<FAudioMeterInfo>& InAudioMeterInfo);
		void SetName(const FText& InName);

		bool IsUsingLevelMeterGrid() const { return bUsingLevelMeterGrid; }

	protected:
		TSharedRef<SWidget> BuildMeterWidget(const TSharedRef<FAudioMeterInfo>& InAudioMeterInfo, bool bInUseLevelMeterGrid);

		TSharedPtr<SAtomLevelMeterBase> AtomMeterWidget;
		FText NameText;
		bool bUsingLevelMeterGrid = false;
	};
} // namespace
