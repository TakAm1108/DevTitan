
#pragma once

#include "Templates/SharedPointer.h"
#include "UObject/ObjectPtr.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

#if WITH_EDITOR
struct FKeyEvent;
class FUICommandList;
class SWidget;
class UObject;

namespace Atom::Insights
{
	class IObjectDashboardEntry;

	// Helper for adding editor-only commands to the context menu of an Atom Insights dashboard
	class FAssetEditorContextMenuHelper
	{
	public:
		CRI_API FAssetEditorContextMenuHelper();

		CRI_API TSharedPtr<SWidget> ContructContextMenuOptions();
		CRI_API bool ProcessCommandBindings(const FKeyEvent& InKeyEvent) const;

		CRI_API void SetAssetEntry(const TSharedPtr<IObjectDashboardEntry>& InEntry);
		CRI_API void ResetAssetEntry();

	private:
		void BindCommands();

		bool BrowseToAsset() const;
		bool OpenAsset() const;

		TObjectPtr<UObject> GetEditableAsset() const;

		TSharedPtr<FUICommandList> CommandList;
		TWeakPtr<IObjectDashboardEntry> Entry;
	};
} // namespace

#endif // WITH_EDITOR

#undef CRI_API
