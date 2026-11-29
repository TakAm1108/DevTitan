
#pragma once

#include "Framework/Commands/Commands.h"
#include "Templates/SharedPointer.h"

class FUICommandInfo;

namespace Atom::Insights
{
	class FAtomSignalFlowEditorCommands : public TCommands<FAtomSignalFlowEditorCommands>
	{
	public:
		FAtomSignalFlowEditorCommands();

		virtual void RegisterCommands() override;

		// Toggles
		TSharedPtr<const FUICommandInfo> GetToggleHorizontalViewCommand() const { return ToggleHorizontalView; }
		TSharedPtr<const FUICommandInfo> GetJustifyEdgeCommand() const { return JustifyEdge; }
		TSharedPtr<const FUICommandInfo> GetJustifyCenterCommand() const { return JustifyCenter; }
		TSharedPtr<const FUICommandInfo> GetShowNodeDetailsCommand() const { return ShowNodeDetails; }
		TSharedPtr<const FUICommandInfo> GetToggleAnimateWiresCommand() const { return ToggleAnimateWires; }

		// Actions
		TSharedPtr<const FUICommandInfo> GetCenterViewCommand() const { return CenterView; }

	private:
		// Toggles
		TSharedPtr<FUICommandInfo> ToggleHorizontalView;

		TSharedPtr<FUICommandInfo> JustifyEdge;
		TSharedPtr<FUICommandInfo> JustifyCenter;

		TSharedPtr<FUICommandInfo> ShowNodeDetails;
		TSharedPtr<FUICommandInfo> ToggleAnimateWires;

		// Actions
		TSharedPtr<FUICommandInfo> CenterView;
	};
} // namespace
