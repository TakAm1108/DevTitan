
#include "CriWareAtomInsightsEditorModule.h"

#include "Features/EditorFeatures.h"
#include "Features/IModularFeatures.h"
#include "Features/IPluginsEditorFeature.h"
#include "Framework/Docking/TabManager.h"
#include "Interfaces/IPluginManager.h"
#include "Modules/ModuleManager.h"
#include "Templates/SharedPointer.h"
#include "TraceServices/ModuleService.h"
#include "UObject/NameTypes.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"

#include "CriWareAtomInsightsEditorLog.h"
#include "CriWareAtomInsightsPluginTemplate.h"
#include "AtomInsightsStyle.h"
#include "AtomInsightsDashboardAssetCommands.h"
#include "AtomInsightsDashboardFactory.h"
#include "AtomInsightsTraceModule.h"

#include "Views/AudioAnalyzerRackDashboardViewFactory.h"
#include "Views/AudioBusDashboardViewFactory.h"
#include "Views/AudioMetersPanelDashboardViewFactory.h"
#include "Views/AtomDetailsDashboardViewFactory.h"
#include "Views/AtomEventLogDashboardViewFactory.h"
#include "Views/AtomSignalFlowDashboardViewFactory.h"
#include "Views/LogDashboardViewFactory.h"
//#include "Views/MonitorViewFactory.h"
#include "Views/SoundDashboardViewFactory.h"
#include "Views/SoundPlotsDashboardViewFactory.h"
#include "Views/SubmixDashboardViewFactory.h"
#include "Views/VirtualLoopDashboardViewFactory.h"
#include "Views/ControlBusDashboardViewFactory.h"
#include "Views/ModulationMatrixDashboardViewFactory.h"
#include "Views/SpatialVisualizerDashboardViewFactory.h"

#define LOCTEXT_NAMESPACE "CriWareAtomInsights"

DEFINE_LOG_CATEGORY(LogCriWareAtomInsightsEditor);

void FCriWareAtomInsightsEditorModule::StartupModule()
{
	// Don't run providers in cook commandlet to avoid additional, unnecessary overhead as audio insights is dormant.
	if (!IsRunningCommandlet())
	{
		RegisterMenus();

		DashboardFactory = MakeShared<Atom::Insights::FEditorDashboardFactory>();

		TSharedRef<Atom::Insights::FSoundDashboardViewFactory> SoundsDashboard = MakeShared<Atom::Insights::FSoundDashboardViewFactory>();
		TSharedRef<Atom::Insights::FSoundPlotsDashboardViewFactory> PlotsDashboard = MakeShared<Atom::Insights::FSoundPlotsDashboardViewFactory>();
		TSharedRef<Atom::Insights::FSubmixDashboardViewFactory> SubmixDashboard = MakeShared<Atom::Insights::FSubmixDashboardViewFactory>();

		//DashboardFactory->RegisterViewFactory(MakeShared<FViewportDashboardViewFactory>());
		//DashboardFactory->RegisterViewFactory(MakeShared<FMonitorDashboardViewFactory>());
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FLogDashboardViewFactory>());
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FAtomEventLogDashboardViewFactory>());
		DashboardFactory->RegisterViewFactory(SoundsDashboard);
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FVirtualLoopDashboardViewFactory>());
		DashboardFactory->RegisterViewFactory(SubmixDashboard);
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FAudioBusDashboardViewFactory>());
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FAudioMetersPanelDashboardViewFactory>());
		DashboardFactory->RegisterViewFactory(PlotsDashboard);
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FAudioAnalyzerRackDashboardViewFactory>());
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FSpatialVisualizerDashboardViewFactory>());
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FAtomDetailsDashboardViewFactory>());
		DashboardFactory->RegisterViewFactory(MakeShared<Atom::Insights::FAtomSignalFlowDashboardViewFactory>());

		// Modulation
		RegisterDashboardViewFactory(MakeShared<Atom::Insights::FControlBusDashboardViewFactory>());
		RegisterDashboardViewFactory(MakeShared<Atom::Insights::FModulationMatrixDashboardViewFactory>());

		PlotsDashboard->InitPlots(SoundsDashboard);

		// Create a template for adding new dashboards to Atom Insights
		IPluginManager& PluginManager = IPluginManager::Get();
		const TSharedPtr<const IPlugin> Plugin = PluginManager.FindPlugin(UE_PLUGIN_NAME);
		if (Plugin.IsValid())
		{
			const FText TemplateName = LOCTEXT("TemplateLabel", "Atom Insights Template");
			const FText TemplateDescription = LOCTEXT("TemplateDesc", "Create a plugin that has all the C++ boilerplate needed to create your own Atom Insights dashboard.");
			const FString PluginBaseDir = Plugin->GetBaseDir();

			AtomInsightsPluginTemplateDescription = MakeShared<FCriWareAtomInsightsPluginTemplateDescription>(TemplateName, TemplateDescription, PluginBaseDir / TEXT("Templates") / TEXT("Basic"));

			// Register Atom Insights Plugin Template
			IModularFeatures& ModularFeatures = IModularFeatures::Get();

			ModularFeatures.OnModularFeatureRegistered().AddRaw(this, &FCriWareAtomInsightsEditorModule::OnModularFeatureRegistered);
			ModularFeatures.OnModularFeatureUnregistered().AddRaw(this, &FCriWareAtomInsightsEditorModule::OnModularFeatureUnregistered);

			if (ModularFeatures.IsModularFeatureAvailable(EditorFeatures::PluginsEditor))
			{
				OnModularFeatureRegistered(EditorFeatures::PluginsEditor, &ModularFeatures.GetModularFeature<IPluginsEditorFeature>(EditorFeatures::PluginsEditor));
			}
		}
		else
		{
			UE_LOG(LogCriWareAtomInsightsEditor, Warning, TEXT("CriWareAtomInsights plugin not found, plugin template for new dashboards will not be registered."));
		}
	}
}

void FCriWareAtomInsightsEditorModule::ShutdownModule()
{
	if (!IsRunningCommandlet())
	{
		IModularFeatures& ModularFeatures = IModularFeatures::Get();

		ModularFeatures.OnModularFeatureRegistered().RemoveAll(this);
		ModularFeatures.OnModularFeatureUnregistered().RemoveAll(this);

		if (ModularFeatures.IsModularFeatureAvailable(EditorFeatures::PluginsEditor))
		{
			OnModularFeatureUnregistered(EditorFeatures::PluginsEditor, &ModularFeatures.GetModularFeature<IPluginsEditorFeature>(EditorFeatures::PluginsEditor));
		}

		AtomInsightsPluginTemplateDescription.Reset();
		DashboardFactory.Reset();
	}
}

void FCriWareAtomInsightsEditorModule::RegisterDashboardViewFactory(TSharedRef<Atom::Insights::IDashboardViewFactory> InDashboardFactory)
{
	DashboardFactory->RegisterViewFactory(InDashboardFactory);
}

void FCriWareAtomInsightsEditorModule::UnregisterDashboardViewFactory(FName InName)
{
	DashboardFactory->UnregisterViewFactory(InName);
}

FAtomRuntimeId FCriWareAtomInsightsEditorModule::GetRuntimeID() const
{
	return DashboardFactory->GetRuntimeID();
}

bool FCriWareAtomInsightsEditorModule::IsModuleLoaded()
{
	return FModuleManager::Get().IsModuleLoaded(AtomInsightsEditorModuleName);
}

FCriWareAtomInsightsEditorModule& FCriWareAtomInsightsEditorModule::GetChecked()
{
	return static_cast<FCriWareAtomInsightsEditorModule&>(FModuleManager::GetModuleChecked<ICriWareAtomInsightsEditorModule>(AtomInsightsEditorModuleName));
}

IAtomInsightsTraceModule& FCriWareAtomInsightsEditorModule::GetTraceModule()
{
	ICriWareAtomInsightsModule& InsightsModule = ICriWareAtomInsightsModule::GetChecked();
	return InsightsModule.GetTraceModule();
}

Atom::Insights::FAtomInsightsTimingViewExtender& FCriWareAtomInsightsEditorModule::GetTimingViewExtender()
{
	ICriWareAtomInsightsModule& InsightsModule = ICriWareAtomInsightsModule::GetChecked();
	return InsightsModule.GetTimingViewExtender();
}

Atom::Insights::FAtomInsightsCacheManager& FCriWareAtomInsightsEditorModule::GetCacheManager()
{
	ICriWareAtomInsightsModule& InsightsModule = ICriWareAtomInsightsModule::GetChecked();
	return InsightsModule.GetCacheManager();
}

Atom::Insights::FAtomInsightsDetailsSelectionManager& FCriWareAtomInsightsEditorModule::GetDetailsSelectionManager()
{
	ICriWareAtomInsightsModule& InsightsModule = ICriWareAtomInsightsModule::GetChecked();
	return InsightsModule.GetDetailsSelectionManager();
}

TSharedRef<Atom::Insights::FEditorDashboardFactory> FCriWareAtomInsightsEditorModule::GetDashboardFactory()
{
	return DashboardFactory->AsShared();
}

const TSharedRef<Atom::Insights::FEditorDashboardFactory> FCriWareAtomInsightsEditorModule::GetDashboardFactory() const
{
	return DashboardFactory->AsShared();
}

TSharedRef<SDockTab> FCriWareAtomInsightsEditorModule::CreateDashboardTabWidget(const FSpawnTabArgs& Args)
{
	return DashboardFactory->MakeDockTabWidget(Args);
}

void FCriWareAtomInsightsEditorModule::RegisterMenus()
{
	const IWorkspaceMenuStructure& MenuStructure = WorkspaceMenu::GetMenuStructure();
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner("ADX AtomInsights", FOnSpawnTab::CreateRaw(this, &FCriWareAtomInsightsEditorModule::CreateDashboardTabWidget))
		.SetDisplayName(LOCTEXT("OpenDashboard_TabDisplayName", "ADX Atom Insights"))
		.SetTooltipText(LOCTEXT("OpenDashboard_TabTooltip", "Opens ADX Atom Insights, an extensible suite of tools and visualizers which enable monitoring and debugging ADX Atom audio engine in the Unreal Engine."))
		.SetGroup(MenuStructure.GetToolsCategory())
		.SetIcon(Atom::Insights::FSlateStyle::Get().CreateIcon("AtomInsights.Icon.Dashboard"));
};

void FCriWareAtomInsightsEditorModule::OnModularFeatureRegistered(const FName& Name, IModularFeature* ModularFeature)
{
	if (Name == EditorFeatures::PluginsEditor && ModularFeature != nullptr && AtomInsightsPluginTemplateDescription.IsValid())
	{
		IPluginsEditorFeature* PluginEditor = static_cast<IPluginsEditorFeature*>(ModularFeature);
		PluginEditor->RegisterPluginTemplate(AtomInsightsPluginTemplateDescription.ToSharedRef());
	}
}

void FCriWareAtomInsightsEditorModule::OnModularFeatureUnregistered(const FName& Name, IModularFeature* ModularFeature)
{
	if (Name == EditorFeatures::PluginsEditor && ModularFeature != nullptr && AtomInsightsPluginTemplateDescription.IsValid())
	{
		IPluginsEditorFeature* PluginEditor = static_cast<IPluginsEditorFeature*>(ModularFeature);
		PluginEditor->UnregisterPluginTemplate(AtomInsightsPluginTemplateDescription.ToSharedRef());
	}
}

#undef LOCTEXT_NAMESPACE // CriWareAtomInsights

IMPLEMENT_MODULE(FCriWareAtomInsightsEditorModule, CriWareAtomInsightsEditor)
