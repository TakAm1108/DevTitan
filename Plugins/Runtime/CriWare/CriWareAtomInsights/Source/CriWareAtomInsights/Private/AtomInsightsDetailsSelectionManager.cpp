
#include "AtomInsightsDetailsSelectionManager.h"

#if WITH_EDITOR

namespace Atom::Insights
{
	void FAtomInsightsDetailsSelectionManager::SetSelectedAsset(TObjectPtr<UObject> InAsset)
	{
		if (SelectedAsset.Get() != InAsset)
		{
			SelectedAsset = InAsset;
			OnAssetSelectionChanged.Broadcast(InAsset);
		}
	}

	void FAtomInsightsDetailsSelectionManager::ClearSelection()
	{
		SetSelectedAsset(nullptr);
	}

	TWeakObjectPtr<UObject> FAtomInsightsDetailsSelectionManager::GetSelectedAsset() const
	{
		return SelectedAsset;
	}
} // namespace

#endif // WITH_EDITOR
