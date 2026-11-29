
#pragma once

#include "Framework/Commands/Commands.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Templates/SharedPointer.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace Atom::Insights { class FDashboardAssetCommands; }

UE_DECLARE_TCOMMANDS(Atom::Insights::FDashboardAssetCommands, CRI_API)

namespace Atom::Insights
{
	class FDashboardAssetCommands : public TCommands<FDashboardAssetCommands>
	{
	public:

		CRI_API FDashboardAssetCommands();

		CRI_API virtual void RegisterCommands() override;

		CRI_API virtual void AddAssetCommands(FToolBarBuilder& OutToolbarBuilder) const;

		CRI_API virtual TSharedPtr<const FUICommandInfo> GetBrowserSyncCommand() const;
		CRI_API virtual TSharedPtr<const FUICommandInfo> GetOpenCommand() const;
		CRI_API virtual TSharedPtr<const FUICommandInfo> GetSaveCommand() const;
		CRI_API virtual TSharedPtr<const FUICommandInfo> GetSaveAllCommand() const;

		CRI_API virtual TSharedPtr<const FUICommandInfo> GetStartCommand() const;
		CRI_API virtual TSharedPtr<const FUICommandInfo> GetStopCommand() const;

		CRI_API virtual TSharedPtr<const FUICommandInfo> GetTraceBookmarkCommand() const;

	private:

		FSlateIcon GetStartIcon() const;
		FSlateIcon GetStopIcon() const;

		/** Selects the sound in the content browser. */
		TSharedPtr<FUICommandInfo> BrowserSync;

		/** Opens the sound asset in the content browser. */
		TSharedPtr<FUICommandInfo> Open;

		/** Saves the selected asset. */
		TSharedPtr<FUICommandInfo> Save;

		/** Saves all dirty assets. */
		TSharedPtr<FUICommandInfo> SaveAll;

		/** Starts the trace session & enables the required audio channels on. */
		TSharedPtr<FUICommandInfo> Start;

		/** Stops the trace session & disables the required audio channels off. */
		TSharedPtr<FUICommandInfo> Stop;

		/** Places a bookmark inside a trace file. */
		TSharedPtr<FUICommandInfo> CreateTraceBookmark;
	};
} // namespace

#undef CRI_API

