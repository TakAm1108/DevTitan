
#include "CriWareAtomInsightsModule.h"

#include "Features/IModularFeatures.h"
#include "Framework/Docking/TabManager.h"
#include "Modules/ModuleManager.h"
#include "Templates/SharedPointer.h"
#include "TraceServices/ModuleService.h"
#include "UObject/NameTypes.h"

#include "CriWareAtomInsightsLog.h"
#include "AtomAssetEditorCommands.h"
#include "AtomInsightsDashboardAssetCommands.h"
#include "AtomInsightsDashboardFactory.h"
#include "AtomInsightsTraceModule.h"
#include "CriWareAtomInsightsSettings.h"

#if !WITH_EDITOR
#include "AtomInsightsComponent.h"
#include "Views/AtomEventLogDashboardViewFactory.h"
#include "Views/AtomSignalFlowDashboardViewFactory.h"
#include "Views/AudioBusDashboardViewFactory.h"
#include "Views/AudioMetersPanelDashboardViewFactory.h"
#include "Views/OutputMeterDashboardViewFactory.h"
#include "Views/SoundDashboardViewFactory.h"
#include "Views/SoundPlotsDashboardViewFactory.h"
#include "Views/SpatialVisualizerDashboardViewFactory.h"
#include "Views/SubmixDashboardViewFactory.h"
#include "Views/VirtualLoopDashboardViewFactory.h"
#endif // !WITH_EDITOR

#define LOCTEXT_NAMESPACE "CriWareAtomInsights"
DEFINE_LOG_CATEGORY(LogCriWareAtomInsights);

void FCriWareAtomInsightsModule::StartupModule()
{
	// Don't run providers in cook commandlet to avoid additional, unnecessary overhead as Atom insights is dormant.
	if (!IsRunningCommandlet())
	{
#if WITH_EDITOR
		// Re-load settings from engine-wide config so they persist across projects
		GetMutableDefault<UCriWareAtomInsightsSettings>()->LoadConfig(nullptr, *UCriWareAtomInsightsSettings::GetAtomInsightsConfigFilename());
#endif

		TraceModule = MakeUnique<Atom::Insights::FTraceModule>();
		//RewindDebuggerExtension = MakeUnique<FRewindDebugger>();

		IModularFeatures::Get().RegisterModularFeature(TraceServices::ModuleFeatureName, TraceModule.Get());
		//IModularFeatures::Get().RegisterModularFeature(IRewindDebuggerRuntimeExtension::ModularFeatureName, RewindDebuggerExtension.Get());

		DashboardFactory = MakeShared<Atom::Insights::FDashboardFactory>();

		Atom::Insights::FDashboardAssetCommands::Register();

		CacheManager = MakeUnique<Atom::Insights::FAtomInsightsCacheManager>();

#if WITH_EDITOR
		Atom::Insights::FAtomAssetEditorCommands::Register();
#endif // WITH_EDITOR

#if !WITH_EDITOR
		IModularFeatures::Get().RegisterModularFeature(UE::Insights::Timing::TimingViewExtenderFeatureName, &AtomInsightsTimingViewExtender);

		AtomInsightsComponent = Atom::Insights::FAtomInsightsComponent::CreateInstance();

		IUnrealInsightsModule& UnrealInsightsModule = FModuleManager::LoadModuleChecked<IUnrealInsightsModule>("TraceInsights");
		UnrealInsightsModule.RegisterComponent(AtomInsightsComponent);

		TSharedRef<Atom::Insights::FSoundDashboardViewFactory> SoundsDashboard = MakeShared<Atom::Insights::FSoundDashboardViewFactory>();
		TSharedRef<Atom::Insights::FSoundPlotsDashboardViewFactory> PlotsDashboard = MakeShared<Atom::Insights::FSoundPlotsDashboardViewFactory>();
		TSharedRef<Atom::Insights::FSubmixDashboardViewFactory> SubmixDashboard = MakeShared<Atom::Insights::FSubmixDashboardViewFactory>();

		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FAtomEventLogDashboardViewFactory>());
		DashboardFactory->RegisterViewFactory(SoundsDashboard);
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FVirtualLoopDashboardViewFactory>());
		DashboardFactory->RegisterViewFactory(PlotsDashboard);
		DashboardFactory->RegisterViewFactory(SubmixDashboard);
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FAudioBusDashboardViewFactory>());
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FAudioMetersPanelDashboardViewFactory>());
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FOutputMeterDashboardViewFactory>(SubmixDashboard));
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FAtomSignalFlowDashboardViewFactory>());
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FSpatialVisualizerDashboardViewFactory>());

		PlotsDashboard->InitPlots(SoundsDashboard);
#endif // !WITH_EDITOR

		FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([this]
		{
			LLM_SCOPE_BYNAME(TEXT("Insights/AtomInsights"));
			IUnrealInsightsModule& UnrealInsightsModule = FModuleManager::LoadModuleChecked<IUnrealInsightsModule>("TraceInsights");
			if (!UnrealInsightsModule.GetStoreClient())
			{
				UE_LOG(LogCore, Display, TEXT("AtomInsights module auto-connecting to local trace server..."));
				UnrealInsightsModule.ConnectToStore(TEXT("127.0.0.1"));
				UnrealInsightsModule.CreateSessionViewer(false);
			}
		});
	}
}

void FCriWareAtomInsightsModule::ShutdownModule()
{
	if (!IsRunningCommandlet())
	{
#if !WITH_EDITOR
		IUnrealInsightsModule& UnrealInsightsModule = FModuleManager::LoadModuleChecked<IUnrealInsightsModule>("TraceInsights");
		UnrealInsightsModule.UnregisterComponent(AtomInsightsComponent);

		AtomInsightsComponent.Reset();

		IModularFeatures::Get().UnregisterModularFeature(TraceServices::ModuleFeatureName, &AtomInsightsTimingViewExtender);
#endif // !WITH_EDITOR

		Atom::Insights::FDashboardAssetCommands::Unregister();

		DashboardFactory.Reset();

		IModularFeatures::Get().UnregisterModularFeature(TraceServices::ModuleFeatureName, TraceModule.Get());
		TraceModule.Reset();

		//IModularFeatures::Get().UnregisterModularFeature(IRewindDebuggerRuntimeExtension::ModularFeatureName, RewindDebuggerExtension.Get());
		//RewindDebuggerExtension.Reset();

		CacheManager.Reset();

#if WITH_EDITOR
		Atom::Insights::FAtomAssetEditorCommands::Unregister();
#endif // WITH_EDITOR
	}
}

void FCriWareAtomInsightsModule::RegisterDashboardViewFactory(TSharedRef<Atom::Insights::IDashboardViewFactory> InDashboardFactory)
{
	DashboardFactory->RegisterViewFactory(InDashboardFactory);
}

void FCriWareAtomInsightsModule::UnregisterDashboardViewFactory(FName InName)
{
	DashboardFactory->UnregisterViewFactory(InName);
}

FAtomRuntimeId FCriWareAtomInsightsModule::GetRuntimeID() const
{
	return DashboardFactory->GetRuntimeID();
}

FCriWareAtomInsightsModule& FCriWareAtomInsightsModule::GetChecked()
{
	return static_cast<FCriWareAtomInsightsModule&>(FModuleManager::GetModuleChecked<FCriWareAtomInsightsModule>(GetName()));
}

FCriWareAtomInsightsModule* FCriWareAtomInsightsModule::GetModulePtr()
{
	if (ICriWareAtomInsightsModule* AtomInsightsModulePtr = FModuleManager::LoadModulePtr<ICriWareAtomInsightsModule>("CriWareAtomInsights"))
	{
		return static_cast<FCriWareAtomInsightsModule*>(AtomInsightsModulePtr);
	}

	return nullptr;
}

TSharedRef<Atom::Insights::FDashboardFactory> FCriWareAtomInsightsModule::GetDashboardFactory()
{
	return DashboardFactory->AsShared();
}

const TSharedRef<Atom::Insights::FDashboardFactory> FCriWareAtomInsightsModule::GetDashboardFactory() const
{
	return DashboardFactory->AsShared();
}

IAtomInsightsTraceModule& FCriWareAtomInsightsModule::GetTraceModule()
{
	return *TraceModule;
}

Atom::Insights::FAtomInsightsCacheManager& FCriWareAtomInsightsModule::GetCacheManager()
{
	return *CacheManager;
}

#if WITH_EDITOR
Atom::Insights::FAtomInsightsDetailsSelectionManager& FCriWareAtomInsightsModule::GetDetailsSelectionManager()
{
	return DetailsSelectionManager;
}
#endif // WITH_EDITOR

TSharedRef<SDockTab> FCriWareAtomInsightsModule::CreateDashboardTabWidget(const FSpawnTabArgs& Args)
{
	return DashboardFactory->MakeDockTabWidget(Args);
}

#undef LOCTEXT_NAMESPACE // CriWareAtomInsights

IMPLEMENT_MODULE(FCriWareAtomInsightsModule, CriWareAtomInsights)
