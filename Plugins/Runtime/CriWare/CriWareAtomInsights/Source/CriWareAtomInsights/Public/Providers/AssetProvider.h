
#pragma once

#if WITH_EDITOR
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Delegates/Delegate.h"
#include "ProfilingDebugging/TraceAuxiliary.h"

#include "Atom/AtomRuntimeManager.h"
#include "Atom/AtomRuntime.h"
#include "ICriWareAtomInsightsModule.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace Atom::Insights
{
	template <typename TAsset>
	class TAssetProvider
	{
	public:
		CRI_API TAssetProvider()
		{
			FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");

			AssetRegistryModule.Get().OnAssetAdded().AddRaw(this, &TAssetProvider::HandleOnAssetAdded);
			AssetRegistryModule.Get().OnAssetRemoved().AddRaw(this, &TAssetProvider::HandleOnAssetRemoved);
			AssetRegistryModule.Get().OnFilesLoaded().AddRaw(this, &TAssetProvider::HandleOnFilesLoaded);

			FAtomRuntimeManagerDelegates::OnAtomRuntimeCreated.AddRaw(this, &TAssetProvider::HandleOnActiveAtomRuntimeCreated);
			FAtomRuntimeManagerDelegates::OnAtomRuntimeDestroyed.AddRaw(this, &TAssetProvider::HandleOnActiveAtomRuntimeDestroyed);

			FTraceAuxiliary::OnTraceStarted.AddRaw(this, &TAssetProvider::HandleOnTraceStarted);
		}

		CRI_API virtual ~TAssetProvider()
		{
			if (FAssetRegistryModule* AssetRegistryModule = FModuleManager::GetModulePtr<FAssetRegistryModule>("AssetRegistry"))
			{
				AssetRegistryModule->Get().OnAssetAdded().RemoveAll(this);
				AssetRegistryModule->Get().OnAssetRemoved().RemoveAll(this);
				AssetRegistryModule->Get().OnFilesLoaded().RemoveAll(this);
			}

			FAtomRuntimeManagerDelegates::OnAtomRuntimeCreated.RemoveAll(this);
			FAtomRuntimeManagerDelegates::OnAtomRuntimeDestroyed.RemoveAll(this);

			FTraceAuxiliary::OnTraceStarted.RemoveAll(this);
		}

		CRI_API void RequestEntriesUpdate()
		{
			UpdateAssetNames();
		}

		DECLARE_DELEGATE_OneParam(FOnAssetAdded, const FString& /*AssetPath*/);
		FOnAssetAdded OnAssetAdded;

		DECLARE_DELEGATE_OneParam(FOnAssetRemoved, const FString& /*AssetPath*/);
		FOnAssetRemoved OnAssetRemoved;

		DECLARE_DELEGATE_OneParam(FOnAssetListUpdated, const TArray<FString>& /*AssetPaths*/);
		FOnAssetListUpdated OnAssetListUpdated;

	private:
		void UpdateAssetNames()
		{
			// Get all assets
			TArray<FAssetData> AssetDataArray;

			FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
			AssetRegistryModule.Get().GetAssetsByClass(FTopLevelAssetPath(TAsset::StaticClass()), AssetDataArray);

			// Collect asset paths
			AssetPaths.Reset();

			constexpr bool bShouldNotify = false;
			for (const FAssetData& AssetData : AssetDataArray)
			{
				AddAssetPath(AssetData.GetObjectPathString(), bShouldNotify);
			}

			AssetPaths.Sort([](const FString& A, const FString& B)
			{
				return A.Compare(B, ESearchCase::IgnoreCase) < 0;
			});

			OnAssetListUpdated.ExecuteIfBound(AssetPaths);
		}

		void AddAssetPath(const FString& InAssetPath, const bool bInShouldNotify)
		{
			const bool bIsAssetPathAlreadAdded = AssetPaths.ContainsByPredicate(
				[&InAssetPath](const FString& AssetPath)
				{
					return AssetPath == InAssetPath;
				});

			if (!bIsAssetPathAlreadAdded)
			{
				AssetPaths.Emplace(InAssetPath);

				if (bInShouldNotify)
				{
					OnAssetAdded.ExecuteIfBound(InAssetPath);
				}
			}
		}

		void RemoveAssetPath(const FString& InAssetPath)
		{
			const int32 NumRemovedItems = AssetPaths.Remove(InAssetPath);
			if (NumRemovedItems > 0)
			{
				OnAssetRemoved.ExecuteIfBound(InAssetPath);
			}
		}

		void HandleOnAssetAdded(const FAssetData& InAssetData)
		{
			if (bAreFilesLoaded && InAssetData.AssetClassPath == FTopLevelAssetPath(TAsset::StaticClass()))
			{
				constexpr bool bShouldNotify = true;
				AddAssetPath(InAssetData.GetObjectPathString(), bShouldNotify);
			}
		}

		void HandleOnAssetRemoved(const FAssetData& InAssetData)
		{
			if (InAssetData.AssetClassPath == FTopLevelAssetPath(TAsset::StaticClass()))
			{
				RemoveAssetPath(InAssetData.GetObjectPathString());
			}
		}

		void HandleOnFilesLoaded()
		{
			bAreFilesLoaded = true;
			UpdateAssetNames();
		}

		void HandleOnActiveAtomRuntimeCreated(FAtomRuntimeId InRuntimeID)
		{
			UpdateAssetNames();
		}

		void HandleOnActiveAtomRuntimeDestroyed(FAtomRuntimeId InRuntimeID)
		{
			if (GIsRunning)
			{
				UpdateAssetNames();
			}
		}

		void HandleOnTraceStarted(FTraceAuxiliary::EConnectionType TraceType, const FString& TraceDestination)
		{
			UpdateAssetNames();
		}

		bool bAreFilesLoaded = false;

		TArray<FString> AssetPaths;
	};
} // namespace

#undef CRI_API

#endif // WITH_EDITOR
