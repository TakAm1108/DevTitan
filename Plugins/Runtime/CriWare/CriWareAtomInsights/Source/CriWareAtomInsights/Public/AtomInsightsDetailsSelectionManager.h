
#pragma once

#if WITH_EDITOR

#include "Delegates/Delegate.h"
#include "UObject/ObjectPtr.h"
#include "UObject/WeakObjectPtr.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace Atom::Insights
{
	class FAtomInsightsDetailsSelectionManager
	{
	public:
		CRI_API void SetSelectedAsset(TObjectPtr<UObject> InAsset);
		CRI_API void ClearSelection();

		CRI_API TWeakObjectPtr<UObject> GetSelectedAsset() const;

		DECLARE_MULTICAST_DELEGATE_OneParam(FOnAssetSelectionChanged, TObjectPtr<UObject> /*SelectedAsset*/);
		FOnAssetSelectionChanged OnAssetSelectionChanged;

	private:
		TWeakObjectPtr<UObject> SelectedAsset;
	};
} // namespace

#undef CRI_API

#endif // WITH_EDITOR
