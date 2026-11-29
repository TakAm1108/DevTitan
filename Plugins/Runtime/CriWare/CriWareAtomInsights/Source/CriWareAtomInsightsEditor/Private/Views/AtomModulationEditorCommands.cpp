
#include "AtomModulationEditorCommands.h"

#include "Framework/Commands/InputChord.h"
#include "Framework/Commands/UICommandInfo.h"

#include "AtomInsightsStyle.h"

#define LOCTEXT_NAMESPACE "AtomModulationInsights"

namespace Atom::Insights
{
	FAtomModulationEditorCommands::FAtomModulationEditorCommands()
		: TCommands<FAtomModulationEditorCommands>("AtomModulationEditorCommands", LOCTEXT("AtomModulationEditorCommands_ContextDescText", "Atom Modulation Editor Commands"), NAME_None, FSlateStyle::GetStyleName())
	{
	}
	
	void FAtomModulationEditorCommands::RegisterCommands()
	{
		UI_COMMAND(Browse, "Browse To Asset", "Browses to the selected sound asset in the content browser.", EUserInterfaceActionType::Button, FInputChord(EKeys::B, EModifierKey::Control));
		UI_COMMAND(Edit, "Edit", "Opens the selected sound for edit.", EUserInterfaceActionType::Button, FInputChord(EKeys::E, EModifierKey::Control));
	}
} // namespace

#undef LOCTEXT_NAMESPACE
