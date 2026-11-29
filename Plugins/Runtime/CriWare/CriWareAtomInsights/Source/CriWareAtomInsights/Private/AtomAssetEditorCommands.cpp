
#include "AtomAssetEditorCommands.h"

#include "AtomInsightsStyle.h"
#include "Framework/Commands/InputChord.h"
#include "Framework/Commands/UICommandInfo.h"

#define LOCTEXT_NAMESPACE "AtomInsights.AtomAssetEditorCommands"

namespace Atom::Insights
{
	FAtomAssetEditorCommands::FAtomAssetEditorCommands()
		: TCommands<FAtomAssetEditorCommands>("AtomAssetEditorCommands", LOCTEXT("AtomAssetEditorCommands_ContextDescText", "Asset Editor Commands"), NAME_None, Atom::Insights::FSlateStyle::GetStyleName())
	{
	}

	void FAtomAssetEditorCommands::RegisterCommands()
	{
		UI_COMMAND(Browse, "Browse To Asset", "Browses to the selected node asset in the content browser.", EUserInterfaceActionType::Button, FInputChord(EKeys::B, EModifierKey::Control));
		UI_COMMAND(Edit, "Edit", "Opens the selected node for edit.", EUserInterfaceActionType::Button, FInputChord(EKeys::E, EModifierKey::Control));
	}
} // namespace

#undef LOCTEXT_NAMESPACE
