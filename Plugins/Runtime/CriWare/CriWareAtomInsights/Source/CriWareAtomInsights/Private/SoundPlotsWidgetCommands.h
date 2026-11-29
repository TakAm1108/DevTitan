
#pragma once

#include "Framework/Commands/Commands.h"
#include "Templates/SharedPointer.h"

class FUICommandInfo;

namespace Atom::Insights
{
	class FSoundPlotsWidgetCommands : public TCommands<FSoundPlotsWidgetCommands>
	{
	public:
		FSoundPlotsWidgetCommands();

		virtual void RegisterCommands() override;

		TSharedPtr<const FUICommandInfo> GetResetInspectTimestampCommand() const { return ResetInspectTimestampPlots; }

	private:
		TSharedPtr<FUICommandInfo> ResetInspectTimestampPlots;
	};
} // namespace
