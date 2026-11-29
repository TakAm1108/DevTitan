
#pragma once

#include "Containers/Map.h"
#include "Templates/SharedPointer.h"
#include "TraceServices/Model/AnalysisSession.h"
#include "TraceServices/ModuleService.h"
#include "UObject/NameTypes.h"

#include "IAtomInsightsTraceModule.h"

#define CRI_API CRIWAREATOMINSIGHTS_API

namespace Atom::Insights
{
	enum class ETraceMode : uint8
	{
		Monitoring = 0,
		Recording,
		None
	};

	/*class FRewindDebuggerAtomInsightsRuntime : public IRewindDebuggerRuntimeExtension
	{
	public:
		virtual void RecordingStarted() override;
	};*/

	class FTraceModule : public IAtomInsightsTraceModule
	{
	public:

		CRI_API FTraceModule();
		virtual ~FTraceModule();

		//~ Begin TraceServices::IModule Interface
		CRI_API virtual void GetModuleInfo(TraceServices::FModuleInfo& OutModuleInfo) override;
		CRI_API virtual void OnAnalysisBegin(TraceServices::IAnalysisSession& Session) override;
		CRI_API virtual void GetLoggers(TArray<const TCHAR *>& OutLoggers) override;
		CRI_API virtual void GenerateReports(const TraceServices::IAnalysisSession& Session, const TCHAR* CmdLine, const TCHAR* OutputDirectory) override;
		virtual const TCHAR* GetCommandLineArgument() override { return TEXT("atomtrace"); }
		//~ End TraceServices::IModule Interface

		template <typename TraceProviderType>
		TSharedPtr<TraceProviderType> FindAtomTraceProvider() const
		{
			return StaticCastSharedPtr<TraceProviderType>(TraceProviders.FindRef(TraceProviderType::GetName_Static()));
		}

		CRI_API virtual void AddTraceProvider(TSharedPtr<FTraceProviderBase> TraceProvider) override;

		CRI_API virtual void StartTraceAnalysis(const bool bOnlyTraceAtomChannels, const ETraceMode InTraceMode) override;
		CRI_API virtual bool IsTraceAnalysisActive() const override;
		CRI_API virtual void StopTraceAnalysis() override;
		CRI_API virtual void OnOnlyTraceAtomChannelsStateChanged(const bool bOnlyTraceAtomChannels) override;

		CRI_API virtual bool AtomChannelsCanBeManuallyEnabled() const override;

		CRI_API virtual void ExecuteConsoleCommand(const FString& InCommandStr) const override;

		CRI_API virtual void SaveCacheSnapshot() override;

		CRI_API virtual ETraceMode GetTraceMode() const override;

#if !WITH_EDITOR
		virtual void InitializeSessionInfo(const TraceServices::FSessionInfo& SessionInfo) override;
		virtual void RequestChannelUpdate() override;
		virtual void ResetTicker() override;
		virtual bool TraceControllerIsAvailable() const override;
#else
		virtual bool IsAtomInsightsTrace() const override { return bIsAtomInsightsTrace; }
#endif

		DECLARE_MULTICAST_DELEGATE_OneParam(FOnAnalysisStarting, const double /*Timestamp*/);
		FOnAnalysisStarting OnAnalysisStarting;

	private:
		static const FName GetName();

		static void DisableAllTraceChannels();
		bool EnableAtomInsightsTraceChannels();

		void DisableAtomInsightsTraceChannels() const;

		void CacheCurrentlyEnabledTraceChannels();
		void RestoreCachedChannels() const;

#if !WITH_EDITOR
		CRI_API bool IsSessionInfoAvailable() const;
		CRI_API bool GetAtomTracesAreEnabled() const;
		CRI_API void SendDiscoveryRequestToTraceController() const;
		CRI_API void OnSessionsUpdated();

		bool Tick(float DeltaTime);
#else
		CRI_API void OnTraceStopped(FTraceAuxiliary::EConnectionType InTraceType, const FString& InTraceDestination);
#endif

		TMap<FName, TSharedPtr<FTraceProviderBase>> TraceProviders;
		TArray<FString> ChannelsToRestore;
		//FRewindDebuggerAtomInsightsRuntime RewindDebugger;

		ETraceMode CurrentTraceMode = ETraceMode::None;

		bool bTraceAnalysisHasStarted = false;
		bool bAtomTraceChannelsEnabled = false;
		bool bIsAtomInsightsTrace = false;

#if !WITH_EDITOR
		FGuid InstanceID;

		FTickerDelegate OnTick;
		FTSTicker::FDelegateHandle OnTickHandle;

		const TArray<FString> AtomChannels;
		const TArray<FString> EmptyArray;
#endif
	};
} // namespace

#undef CRI_API
