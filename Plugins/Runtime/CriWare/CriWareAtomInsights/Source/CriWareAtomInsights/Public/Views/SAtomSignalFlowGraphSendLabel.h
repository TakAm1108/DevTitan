
#pragma once

#include "Messages/AtomSignalFlowEntryKey.h"
#include "Widgets/SCompoundWidget.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

class SImage;
class SOverlay;
class STextBlock;

namespace Atom::Insights
{
	class SAtomSignalFlowGraphSendLabel : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SAtomSignalFlowGraphSendLabel)
			: _ReceiverEntryType(ESignalFlowEntryType::AtomRuntime),
			_SendLevel(),
			_GraphOrientation(EOrientation::Orient_Vertical),
			_ZoomScaleFactor(1.0f)
		{
		}

		SLATE_ARGUMENT(ESignalFlowEntryType, ReceiverEntryType)

		SLATE_ATTRIBUTE(TOptional<float>, SendLevel)
		SLATE_ATTRIBUTE(EOrientation, GraphOrientation)
		SLATE_ATTRIBUTE(float, ZoomScaleFactor)

		SLATE_END_ARGS()

		CRI_API void Construct(const FArguments& InArgs);

		CRI_API virtual FVector2D ComputeDesiredSize(float InLayoutScaleMultiplier) const override;

		CRI_API bool ValueIsSet() const;

	private:
		TSharedRef<STextBlock> CreateOutputLabelText(const FText& ToolTipText) const;
		TSharedRef<SOverlay> CreatePinIconWidget(const FText& ToolTipText, const ESignalFlowEntryType ReceiverEntryType);

		TAttribute<TOptional<float>> SendLevel;
		TAttribute<EOrientation> GraphOrientation;
		TAttribute<float> ZoomScaleFactor;

		TSharedPtr<SImage> OutputPinImage;
	};
} // namespace

#undef CRI_API
