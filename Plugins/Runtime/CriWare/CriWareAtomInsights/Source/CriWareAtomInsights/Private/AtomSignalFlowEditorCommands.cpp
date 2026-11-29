
#include "AtomSignalFlowEditorCommands.h"

#include "Framework/Commands/InputChord.h"
#include "Framework/Commands/UICommandInfo.h"

#include "AtomInsightsStyle.h"

#define LOCTEXT_NAMESPACE "AtomInsights"

namespace Atom::Insights
{
	FAtomSignalFlowEditorCommands::FAtomSignalFlowEditorCommands()
		: TCommands<FAtomSignalFlowEditorCommands>("AtomSignalFlowEditorCommands", LOCTEXT("AtomSignalFlowEditorCommands_ContextDescText", "Atom Signal Flow Editor Commands"), NAME_None, Atom::Insights::FSlateStyle::GetStyleName())
	{
	}

	void FAtomSignalFlowEditorCommands::RegisterCommands()
	{
		UI_COMMAND(ToggleHorizontalView, "Horizontal Flow", "Toggles between horizontally/vertically orienting the Signal Flow graph.", EUserInterfaceActionType::ToggleButton, FInputChord(EKeys::H, EModifierKey::Control));

		UI_COMMAND(JustifyEdge, "Edge", "Position nodes towards one edge of the graph.", EUserInterfaceActionType::RadioButton, FInputChord(EKeys::E, EModifierKey::Control));
		UI_COMMAND(JustifyCenter, "Center", "Position nodes around the center of the graph.", EUserInterfaceActionType::RadioButton, FInputChord(EKeys::C, EModifierKey::Control));

		UI_COMMAND(ShowNodeDetails, "Show Node Details", "Toggles visibility of node details.", EUserInterfaceActionType::ToggleButton, FInputChord(EKeys::D, EModifierKey::Control));
		UI_COMMAND(ToggleAnimateWires, "Animate Wires", "Toggles whether connection wire animations driven by amplitude envelope values are enabled in the Signal Flow graph.", EUserInterfaceActionType::ToggleButton, FInputChord());

		UI_COMMAND(CenterView, "Center View", "Focus the graph view on the selected node.", EUserInterfaceActionType::Button, FInputChord(EKeys::F, EModifierKey::Control));
	}

} // namespace

#undef LOCTEXT_NAMESPACE
