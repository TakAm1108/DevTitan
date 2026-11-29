
#pragma once

#include "UObject/NameTypes.h"

#include "AtomInsightsTraceProviderBase.h"
#include "Messages/AudioBusTraceMessages.h"

#if WITH_EDITOR
#include "Delegates/Delegate.h"
#include "Providers/AssetProvider.h"
#endif // WITH_EDITOR

#if WITH_EDITOR
class UAtomAudioBus;
#endif // WITH_EDITOR

namespace Atom::Insights
{
	class FAudioBusTraceProvider : public TRuntimeDataMapTraceProvider<uint32, TSharedPtr<FAudioBusDashboardEntry>>, public TSharedFromThis<FAudioBusTraceProvider>
	{
	public:
		FAudioBusTraceProvider();
		virtual ~FAudioBusTraceProvider();

		static FName GetName_Static();

		virtual UE::Trace::IAnalyzer* ConstructAnalyzer(TraceServices::IAnalysisSession& InSession) override;

		void RequestEntriesUpdate();
		DECLARE_DELEGATE_OneParam(FOnAudioBusChanged, const uint32 /*AudioBusID*/);
		FOnAudioBusChanged OnAudioBusAdded;
		FOnAudioBusChanged OnAudioBusRemoved;
		FOnAudioBusChanged OnAudioBusStarted;

		DECLARE_DELEGATE(FOnAudioBusListUpdated);
		FOnAudioBusListUpdated OnAudioBusListUpdated;

		DECLARE_DELEGATE(FOnTimeMarkerUpdated);
		FOnTimeMarkerUpdated OnTimeMarkerUpdated;

#if WITH_EDITOR
		// Broadcast when an existing entry's Name is upgraded from a runtime-trace-provided
		// name to the asset-resolved one, so the dashboard can refresh its displayed label.
		DECLARE_MULTICAST_DELEGATE_OneParam(FOnAudioBusNameResolved, const uint32 /*AudioBusID*/);
		FOnAudioBusNameResolved OnAudioBusNameResolved;

		// Returns the best known name for this bus (asset-resolved if available), or InFallbackName.
		FString GetResolvedBusName(const FAtomRuntimeId InRuntimeID, const uint32 InAudioBusID, const FString& InFallbackName) const;
#endif // WITH_EDITOR

	protected:
		virtual void OnTraceChannelsEnabled() override;

	private:
		virtual bool ProcessMessages() override;

#if WITH_EDITOR
		virtual void OnTimeControlMethodReset() override;

		void HandleOnAudioBusAssetAdded(const FString& InAssetPath);
		void HandleOnAudioBusAssetRemoved(const FString& InAssetPath);
		void HandleOnAudioBusAssetListUpdated(const TArray<FString>& InAssetPaths);

		// Applies the asset-resolved name/channel info to this bus's entry in every active
		// runtime; returns true if any existing entry's Name was upgraded.
		bool ApplyAssetEntryToAllRuntimes(const FString& InAssetPath, const TObjectPtr<UAtomAudioBus> InAudioBus, const uint32 InAudioBusID);
#endif // WITH_EDITOR

		virtual void OnTimingViewTimeMarkerChanged(double TimeMarker) override;

		FAudioBusMessages TraceMessages;

#if WITH_EDITOR
		TAssetProvider<UAtomAudioBus> AudioBusAssetProvider;
		bool bAssetsUpdated = false;
#endif // WITH_EDITOR
	};
} // namespace
