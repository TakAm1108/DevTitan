
#include "Views/AudioAnalyzerRackDashboardViewFactory.h"

#include "UObject/WeakObjectPtr.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Modules/ModuleManager.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"

#include "CriWareAtomInsightsEditorModule.h"
#include "AtomInsightsEditorDashboardFactory.h"
#include "AtomInsightsStyle.h"
#include "Analyzers/SubmixAudioAnalyzerRack.h"

#include "Atom/AtomRuntime.h"
#include "Atom/AtomRuntimeManager.h"
#include "Atom/AtomRack.h"
#include "Atom/AtomBus.h"
#include "Atom/AtomConfig.h"

#define LOCTEXT_NAMESPACE "AtomInsights"

namespace Atom::Insights
{
	FName FAudioAnalyzerRackDashboardViewFactory::GetName() const
	{
		return "AudioAnalyzerRack";
	}

	FText FAudioAnalyzerRackDashboardViewFactory::GetDisplayName() const
	{
		return LOCTEXT("AudioDashboard_DashboardsAnalyzerRackTab_DisplayName", "Analyzers");
	}

	EDefaultDashboardTabStack FAudioAnalyzerRackDashboardViewFactory::GetDefaultTabStack() const
	{
		return EDefaultDashboardTabStack::AudioAnalyzerRack;
	}

	FSlateIcon FAudioAnalyzerRackDashboardViewFactory::GetIcon() const
	{
		return FSlateStyle::Get().CreateIcon("AtomInsights.Icon");
	}

	TSharedRef<SWidget> FAudioAnalyzerRackDashboardViewFactory::MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs)
	{
		// Create SubmixAudioAnalyzerRack (use MainSubmix as default)

		if (FAtomRuntimeManager* RuntimeManager = FAtomRuntimeManager::Get())
		{
			if (auto Runtime = RuntimeManager->GetActiveAtomRuntime(); Runtime.IsValid())
			{
				MainSubmix = Cast<UAtomRackBase>(Runtime->GetMasterRack());
			}
		}

		if (!MainSubmix)
		{
			if (TWeakObjectPtr<UCriWareCoreSettings> AudioSettings = GetMutableDefault<UCriWareCoreSettings>();
				AudioSettings.IsValid())
			{
				MainSubmix = Cast<UAtomRackBase>(AudioSettings->MasterRack.ResolveObject());
			}
		}

		if (MainSubmix)
		{
			UAtomRackWithParentBase* MainRack = Cast<UAtomRackWithParentBase>(MainSubmix);

			// prefer use the main bus since spectrogram and osciloscope for Racks cannot works.
			SubmixAudioAnalyzerRack = MakeShared<FSubmixAudioAnalyzerRack>(MainRack->MasterBus);
			//SubmixAudioAnalyzerRack = MakeShared<FSubmixAudioAnalyzerRack>(MainSubmix);

			RefreshAvailableBuses();

			// Reflect the default selection (MainRack's MasterBus) in the combo box label,
			// instead of a generic placeholder, since it's already what's being displayed.
			auto FindByBus = [MainRack](const TSharedPtr<FAudioAnalyzerRackBusEntry>& Entry) { return Entry->Bus.Get() == MainRack->MasterBus; };
			if (TSharedPtr<FAudioAnalyzerRackBusEntry>* FoundEntry = DeviceBuses.FindByPredicate(FindByBus))
			{
				SelectedBusEntry = *FoundEntry;
			}
			else if (TSharedPtr<FAudioAnalyzerRackBusEntry>* FoundInRegular = RegularBuses.FindByPredicate(FindByBus))
			{
				SelectedBusEntry = *FoundInRegular;
			}

			SubmixAudioAnalyzerRack->SetTitleWidget(BuildBusSelectorComboBox());

			TSharedPtr<FEditorDashboardFactory> DashboardFactory = FCriWareAtomInsightsEditorModule::GetChecked().GetDashboardFactory();
			if (DashboardFactory.IsValid())
			{
				DashboardFactory->OnActiveAtomRuntimeChanged.RemoveAll(this);
				DashboardFactory->OnActiveAtomRuntimeChanged.AddSP(this, &FAudioAnalyzerRackDashboardViewFactory::HandleOnActiveAtomRuntimeChanged);
			}
		}

		if (!SubmixAudioAnalyzerRack.IsValid())
		{
			return SNew(SColorBlock)
				.Color(FSlateStyle::Get().GetColor("AtomInsights.Analyzers.BackgroundColor"));
		}

		return SubmixAudioAnalyzerRack->MakeWidget(OwnerTab, SpawnTabArgs);
	}

	static void GetBusOutputInfoFromConfig(const UAtomBus* InAtomBus, bool& bIsOutput, bool& bIsSoundfield)
	{
		check(InAtomBus);

		UAtomRack* Rack = Cast<UAtomRack>(InAtomBus->GetRack());
		if (Rack && Rack->DspBusSetting)
		{
			const auto& DspSetting = Rack->DspBusSetting->GetEditorDspSetting();

			// Look up for bus info then setup to AtomBus
			const auto BusInfoPtr = DspSetting.Buses.FindByPredicate([InAtomBus](const FAtomBusInfo& Info) { return InAtomBus->GetBusName() == Info.Name; });
			if (BusInfoPtr)
			{
				const FAtomBusInfo& BusInfo = *BusInfoPtr;
				bIsOutput = (BusInfo.SoundRendererType != EAtomSoundRendererType::Asr && BusInfo.SoundRendererType != EAtomSoundRendererType::Muted);
				bIsSoundfield = (BusInfo.SoundfieldRendererType != EAtomSoundfieldRendererType::Spatializer && BusInfo.SoundfieldRendererType != EAtomSoundfieldRendererType::Default);
				return;
			}
		}
	}

	void FAudioAnalyzerRackDashboardViewFactory::RefreshAvailableBuses()
	{
		DeviceBuses.Reset();
		RegularBuses.Reset();

		if (FAtomRuntimeManager* RuntimeManager = FAtomRuntimeManager::Get())
		{
			if (auto Runtime = RuntimeManager->GetActiveAtomRuntime(); Runtime.IsValid())
			{
				Runtime->IterateOverRacks([this](const UAtomRackBase* RackBase)
				{
					if (const UAtomRack* Rack = Cast<UAtomRack>(RackBase))
					{
						for (UAtomBus* Bus : Rack->Buses)
						{
							if (Bus)
							{
								TSharedPtr<FAudioAnalyzerRackBusEntry> Entry = MakeShared<FAudioAnalyzerRackBusEntry>();
								Entry->Bus = Bus;
								Entry->DisplayName = FText::Format(LOCTEXT("AudioAnalyzerRack_BusEntry_Format", "{0}:{1}"), FText::FromString(Rack->GetName()), FText::FromString(Bus->GetName()));
								bool bIsDevice = false;

								if (Bus->bOverrideEndpoint && Bus->Endpoint)
								{
									if (const UAtomEndpoint* Endpoint = Cast<UAtomEndpoint>(Bus->Endpoint))
									{
										bIsDevice = (Endpoint->SoundRendererType != EAtomSoundRendererType::Asr && Endpoint->SoundRendererType != EAtomSoundRendererType::Muted);
										(bIsDevice ? DeviceBuses : RegularBuses).Add(Entry);
									}
								}
								else
								{
									bool bIsSpatial = false;
									GetBusOutputInfoFromConfig(Bus, bIsDevice, bIsSpatial);
									if (!bIsSpatial)
									{
										(bIsDevice ? DeviceBuses : RegularBuses).Add(Entry);
									}
								}
							}
						}
					}
				});
			}
		}

		auto SortByName = [](const TSharedPtr<FAudioAnalyzerRackBusEntry>& A, const TSharedPtr<FAudioAnalyzerRackBusEntry>& B)
		{
			return A->DisplayName.CompareToCaseIgnored(B->DisplayName) < 0;
		};
		DeviceBuses.Sort(SortByName);
		RegularBuses.Sort(SortByName);
	}

	TSharedRef<SWidget> FAudioAnalyzerRackDashboardViewFactory::BuildBusSelectorComboBox()
	{
		return SAssignNew(BusComboButton, SComboButton)
			.ButtonStyle(FAppStyle::Get(), "NoBorder")
			.OnGetMenuContent(this, &FAudioAnalyzerRackDashboardViewFactory::BuildBusSelectorMenu)
			.ButtonContent()
			[
				SNew(STextBlock)
				.Text(this, &FAudioAnalyzerRackDashboardViewFactory::GetSelectedBusLabel)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
				.ColorAndOpacity(FAppStyle::Get().GetSlateColor("DefaultForeground"))
			];
	}

	TSharedRef<SWidget> FAudioAnalyzerRackDashboardViewFactory::BuildBusSelectorMenu()
	{
		FMenuBuilder MenuBuilder(/*bInShouldCloseWindowAfterMenuSelection=*/true, nullptr);

		auto AddBusEntries = [this, &MenuBuilder](const TArray<TSharedPtr<FAudioAnalyzerRackBusEntry>>& Entries)
		{
			for (const TSharedPtr<FAudioAnalyzerRackBusEntry>& Entry : Entries)
			{
				MenuBuilder.AddMenuEntry(
					Entry->DisplayName,
					FText::GetEmpty(),
					FSlateIcon(),
					FUIAction(FExecuteAction::CreateSP(this, &FAudioAnalyzerRackDashboardViewFactory::HandleBusSelected, Entry)));
			}
		};

		if (DeviceBuses.Num() > 0)
		{
			MenuBuilder.BeginSection("AudioAnalyzerRack_Outputs", LOCTEXT("AudioAnalyzerRack_OutputsSection", "Outputs"));
			AddBusEntries(DeviceBuses);
			MenuBuilder.EndSection();
		}

		if (RegularBuses.Num() > 0)
		{
			MenuBuilder.BeginSection("AudioAnalyzerRack_Buses", LOCTEXT("AudioAnalyzerRack_BusesSection", "Buses"));
			AddBusEntries(RegularBuses);
			MenuBuilder.EndSection();
		}

		return MenuBuilder.MakeWidget();
	}

	FText FAudioAnalyzerRackDashboardViewFactory::GetSelectedBusLabel() const
	{
		return SelectedBusEntry.IsValid() ? SelectedBusEntry->DisplayName : LOCTEXT("AudioAnalyzerRack_SelectBus", "Select Bus...");
	}

	void FAudioAnalyzerRackDashboardViewFactory::HandleBusSelected(TSharedPtr<FAudioAnalyzerRackBusEntry> InEntry)
	{
		if (!InEntry.IsValid() || !SubmixAudioAnalyzerRack.IsValid())
		{
			return;
		}

		SelectedBusEntry = InEntry;

		if (UAtomBus* Bus = InEntry->Bus.Get())
		{
			SubmixAudioAnalyzerRack->RebuildAudioAnalyzerRack(Bus);
		}
	}

	void FAudioAnalyzerRackDashboardViewFactory::HandleOnActiveAtomRuntimeChanged()
	{
		if (SubmixAudioAnalyzerRack.IsValid())
		{
			UAtomRackWithParentBase* MainRack = Cast<UAtomRackWithParentBase>(MainSubmix);
			SubmixAudioAnalyzerRack->RebuildAudioAnalyzerRack(MainRack->MasterBus);
		}
	}
} // namespace

#undef LOCTEXT_NAMESPACE
