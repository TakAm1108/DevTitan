#include "AtomSpatialVisualizer.h"

#include "UObject/UObjectGlobals.h"
#include "Misc/CoreDelegates.h"

#include "Atom/AtomRuntime.h"
#include "Atom/Mixer/AtomMixerSourceManager.h"

#include "AtomLevelMeter.h"
#include "AtomLevelMeterTypes.h"
#include "AtomLevelMeterStyle.h"

#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/AppStyle.h"

//#include UE_INLINE_GENERATED_CPP_BY_NAME(AtomSpatialVisualizer)

#define LOCTEXT_NAMESPACE "AtomWidgets::FAtomSpatialVisualizer"

namespace AtomWidgets
{

	const FAudioAnalyzerRackUnitTypeInfo FAtomSpatialVisualizer::RackUnitTypeInfo
	{
		.TypeName = TEXT("FAtomSpatialVisualizer"),
		.DisplayName = LOCTEXT("AtomSpatialVisualizerDisplayName", "Spatialisation Visualizer"),
		.OnMakeAudioAnalyzerRackUnit = FOnMakeAudioAnalyzerRackUnit::CreateStatic(&MakeRackUnit),
		.VerticalSizeCoefficient = 0.5f,
	};

	FAtomSpatialVisualizer::FAtomSpatialVisualizer(const FAtomSpatialVisualizerParams& Params)
	{
		Widget = SNew(SAtomSpatialVisualizer)
			.MaxNumSources(Params.NumChannels)
			.ProjectionMode(Params.ProjectionMode)
			.SpeakerLayout(static_cast<ESpatialVisualizerSpeakerLayout>(Params.AudioBus->AudioBusChannels))
			.TrailingFactor(Params.TrailingFactor)
			.OnProjectionModeChanged_Lambda([OnProjectionModeMenuEntryClicked = Params.OnProjectionModeMenuEntryClicked](ESpatialVisualizerProjectionMode NewMode)
			{
				OnProjectionModeMenuEntryClicked.ExecuteIfBound(NewMode);
			});

		Init(Params.NumChannels, Params.AtomRuntimeID, Params.AudioBus);
	}

	FAtomSpatialVisualizer::~FAtomSpatialVisualizer()
	{
	}

	UAtomBus* FAtomSpatialVisualizer::GetBus() const
	{
		return nullptr;
	}

	TSharedRef<SAtomSpatialVisualizer> FAtomSpatialVisualizer::GetWidget() const
	{
		return StaticCastSharedRef<SAtomSpatialVisualizer>(Widget->AsShared());
	}

	void FAtomSpatialVisualizer::Init(const int32 InNumChannels, const FAtomRuntimeId InAtomRuntimeID, TObjectPtr<UAtomAudioBus> InAudioBus)
	{
		AtomRuntimeID = InAtomRuntimeID;

		check(InNumChannels > 0);

		if (auto Runtime = FAtomRuntimeManager::Get()->GetAtomRuntime(AtomRuntimeID); Runtime.IsValid())
		{
			SelectedRack = Runtime->GetMasterRack();
		}
	}

	TStatId FAtomSpatialVisualizer::GetStatId() const
	{
		RETURN_QUICK_DECLARE_CYCLE_STAT(FAtomSpatialVisualizer, STATGROUP_Tickables);
	}

	void FAtomSpatialVisualizer::Tick(float DeltaTime)
	{
		if (Widget.IsValid())
		{
			auto Runtime = FAtomRuntimeManager::Get()->GetAtomRuntime(AtomRuntimeID);
			if (Runtime.IsValid())
			{
				auto GetNormalizedCubePositionForPlayback = [Runtime](const FAtomPlaybackInstance* PlaybackInstance)
					{
						if (!PlaybackInstance)
						{
							return FVector::ZeroVector;
						}

						// Fetch the primary listener transform
						FTransform ListenerTransform;
						Runtime->GetListenerTransform(0, ListenerTransform);

						// Extract the raw spatial position of this wave instance channel
						FVector AbsoluteWavePos = PlaybackInstance->Transform.GetLocation();
						FVector LocalRelativePos = ListenerTransform.InverseTransformPosition(AbsoluteWavePos);

						// Wipe out the massive raw distance numbers, yielding a clean 3D direction vector
						FVector Direction = LocalRelativePos.GetSafeNormal();

						// Pull your attenuation magnitude property (0.0 = near, 1.0 = far)
						const float DistanceAttenuation = PlaybackInstance->GetDistanceAttenuation();
						const float AtomDistanceAttenuation = PlaybackInstance->GetAtomDistanceAttenuation();
						float DistanceMagnitude = FMath::Clamp(1.0f - (DistanceAttenuation * AtomDistanceAttenuation), 0.0f, 1.0f);

						// Apply the corner/wall projection stretch logic
						float MaxAxis = Direction.GetAbsMax();
						FVector CubePosition = FVector::ZeroVector;
						if (MaxAxis > 0.0f)
						{
							CubePosition = FVector(Direction.Y, Direction.X, Direction.Z) / MaxAxis * DistanceMagnitude;
						}

						return CubePosition;
					};

				const TArray<FAtomPlaybackInstance*>& PlaybackInstances = Runtime->GetActivePlaybackInstances();
				const TArray<FAtomActiveSound*>& ActiveSounds = Runtime->GetActiveSounds();

				TSet<uint32> SeenPlayOrders;

				for (int32 InstanceIndex = 0; InstanceIndex < PlaybackInstances.Num(); ++InstanceIndex)
				{
					const FAtomPlaybackInstance* PlaybackInstance = PlaybackInstances[InstanceIndex];
					if (!PlaybackInstance || !PlaybackInstance->SoundData)
					{
						continue;
					}

					FAtomActiveSound* ActiveSound = PlaybackInstance->ActiveSound;

					if (!ActiveSound || !ActiveSounds.Contains(ActiveSound))
					{
						continue;
					}

					// only 3d sound
					if (!ActiveSound->bAllowSpatialization)
					{
						continue;
					}

					// Only show sources playing through the selected Rack.
					UAtomRackBase* PlaybackRack = (PlaybackInstance->SpatializationMethod == EAtomSpatializationAlgorithm::Binaural)
						? Runtime->GetSpatializationRack()
						: (PlaybackInstance->SoundRack ? PlaybackInstance->SoundRack : Runtime->GetMasterRack());

					if (SelectedRack.IsValid() && PlaybackRack != SelectedRack.Get())
					{
						continue;
					}

					ActiveSound->bUpdateMultiEnvelopeValue = true;

					// Keep this source in the same widget slot for its whole lifetime, instead of
					// using InstanceIndex (its transient position in PlaybackInstances, which shifts
					// whenever any other source starts/stops and causes sources to visibly "swap").
					const uint32 PlayOrder = PlaybackInstance->GetPlayOrder();
					SeenPlayOrders.Add(PlayOrder);

					int32* FoundSlot = PlayOrderToSlot.Find(PlayOrder);
					if (!FoundSlot)
					{
						if (FreeSlots.Num() > 0)
						{
							FoundSlot = &PlayOrderToSlot.Add(PlayOrder, FreeSlots.Pop());
						}
						else if (NextFreeSlot < SAtomSpatialVisualizer::MaxAudioSources)
						{
							FoundSlot = &PlayOrderToSlot.Add(PlayOrder, NextFreeSlot++);
						}
					}

					if (FoundSlot)
					{
						const int32 SourceIndex = *FoundSlot;

						// 4. Calculate spatial coordinates using our inverse transform logic
						// We pass the WaveInstance instead of ActiveSound to extract accurate coordinates
						FVector ClampedCubePos = GetNormalizedCubePositionForPlayback(PlaybackInstance);

						// 5. Extract the raw final channel volume (0.0 to 1.0)
						float FinalVolume = PlaybackInstance->GetVolumeWithDistanceAndOcclusionAttenuation()
							* PlaybackInstance->GetDynamicVolume()
							* PlaybackInstance->GetAtomDistanceAttenuation();

						// 6. Push directly to your SAudioSpatializerVisualizer
						Widget->UpdateSource(SourceIndex, ClampedCubePos, FinalVolume);
						Widget->UpdateSourcePeak(SourceIndex, PlaybackInstance->GetEnvelopeValue());
						Widget->SetSourceName(SourceIndex, PlaybackInstance->SoundData->GetFName());
						Widget->SetSourceActive(SourceIndex, true);
					}

				}

				// Deactivate slots whose source is no longer playing.
				for (auto It = PlayOrderToSlot.CreateIterator(); It; ++It)
				{
					if (!SeenPlayOrders.Contains(It->Key))
					{
						Widget->SetSourceActive(It->Value, false);
						FreeSlots.Add(It->Value);
						It.RemoveCurrent();
					}
				}
			}
		}
		//Teardown();
	}

	TSharedRef<SWidget> FAtomSpatialVisualizer::BuildRackSelectorComboBox() const
	{
		return SAssignNew(RackComboButton, SComboButton)
			.ButtonStyle(FAppStyle::Get(), "NoBorder")
			.OnGetMenuContent(this, &FAtomSpatialVisualizer::BuildRackSelectorMenu)
			.ButtonContent()
			[
				SNew(STextBlock)
				.Text(this, &FAtomSpatialVisualizer::GetSelectedRackLabel)
				.ColorAndOpacity(FAppStyle::Get().GetSlateColor("DefaultForeground"))
			];
	}

	TSharedRef<SWidget> FAtomSpatialVisualizer::BuildRackSelectorMenu() const
	{
		FMenuBuilder MenuBuilder(/*bInShouldCloseWindowAfterMenuSelection=*/true, nullptr);

		if (auto Runtime = FAtomRuntimeManager::Get()->GetAtomRuntime(AtomRuntimeID); Runtime.IsValid())
		{
			Runtime->IterateOverRacks([this, &MenuBuilder](const UAtomRackBase* Rack)
			{
				if (!Rack)
				{
					return;
				}

				TWeakObjectPtr<UAtomRackBase> RackPtr = const_cast<UAtomRackBase*>(Rack);
				MenuBuilder.AddMenuEntry(
					FText::FromString(Rack->GetName()),
					FText::GetEmpty(),
					FSlateIcon(),
					FUIAction(FExecuteAction::CreateSP(this, &FAtomSpatialVisualizer::HandleRackSelected, RackPtr)));
			});
		}

		return MenuBuilder.MakeWidget();
	}

	FText FAtomSpatialVisualizer::GetSelectedRackLabel() const
	{
		return SelectedRack.IsValid() ? FText::FromString(SelectedRack->GetName()) : LOCTEXT("AtomSpatialVisualizer_SelectRack", "Select Rack...");
	}

	void FAtomSpatialVisualizer::HandleRackSelected(TWeakObjectPtr<UAtomRackBase> InRack) const
	{
		SelectedRack = InRack;
	}

	TSharedRef<SDockTab> FAtomSpatialVisualizer::SpawnTab(const FSpawnTabArgs& Args) const
	{
		return SNew(SDockTab)
			.Clipping(EWidgetClipping::ClipToBounds)
			.Label(RackUnitTypeInfo.DisplayName)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(6.0f, 4.0f)
				[
					BuildRackSelectorComboBox()
				]
				+ SVerticalBox::Slot()
				.HAlign(HAlign_Fill)
				.VAlign(VAlign_Fill)
				[
					GetWidget()
				]
			];
	}

	namespace FAtomSpatialVisualizerPrivate
	{
		/**
		 * Light wrapper for accessing settings for the visualizer rack unit. Can be passed by value.
		 */
		class FRackUnitSettingsHelper
		{
		public:
			FRackUnitSettingsHelper(const FProperty& InSettingsProperty)
				: SettingsProperty(InSettingsProperty)
			{
				//
			}

			FAtomSpatialVisualizerRackUnitSettings* GetRackUnitSettings() const
			{
				UObject* EditorSettingsObject = GetEditorSettingsObject();
				return SettingsProperty.ContainerPtrToValuePtr<FAtomSpatialVisualizerRackUnitSettings>(EditorSettingsObject);
			}

			void SaveConfig() const
			{
				GetEditorSettingsObject()->SaveConfig();
			}

		private:
			UObject* GetEditorSettingsObject() const
			{
				return SettingsProperty.GetOwnerClass()->GetDefaultObject();
			}

			const FProperty& SettingsProperty;
		};
	}

	TSharedRef<IAudioAnalyzerRackUnit> FAtomSpatialVisualizer::MakeRackUnit(const FAudioAnalyzerRackUnitConstructParams& Params)
	{
		using namespace FAtomSpatialVisualizerPrivate;

		const FAtomLevelMeterDefaultColorStyle& MeterDefaultColorStyle = Params.StyleSet->GetWidgetStyle<FAtomLevelMeterDefaultColorStyle>("AtomLevelMeter.DefaultColorStyle");

		FAtomSpatialVisualizerParams VisualizerParams;
		VisualizerParams.MeterColorStyle = &MeterDefaultColorStyle;

		if (Params.EditorSettingsClass != nullptr)
		{
			// If we have been given a valid editor settings class, bind visualizer options to the settings:
			const FProperty* SpatialVisualizerSettingsProperty = Params.EditorSettingsClass->FindPropertyByName("SpatialVisualizerSettings");
			if (SpatialVisualizerSettingsProperty != nullptr)
			{
				const FRackUnitSettingsHelper SettingsHelper(*SpatialVisualizerSettingsProperty);

				VisualizerParams.ProjectionMode.BindLambda([=]()
					{
						return SettingsHelper.GetRackUnitSettings()->ProjectionMode;
					});
				VisualizerParams.TrailingFactor.BindLambda([=]()
					{
						return SettingsHelper.GetRackUnitSettings()->TrailingFactor;
					});

				VisualizerParams.OnProjectionModeMenuEntryClicked.BindLambda([=](ESpatialVisualizerProjectionMode SelectedValue)
					{
						SettingsHelper.GetRackUnitSettings()->ProjectionMode = SelectedValue;
						SettingsHelper.SaveConfig();
					});
			}
		}

		auto Runtime = FAtomRuntimeManager::Get()->GetAtomRuntime(Params.AudioBusInfo.AtomRuntimeID);
		if (Runtime.IsValid())
		{
			VisualizerParams.NumChannels = Runtime->GetMaxSources();
			VisualizerParams.AtomRuntimeID = Params.AudioBusInfo.AtomRuntimeID;
			VisualizerParams.AudioBus = Params.AudioBusInfo.AudioBus;

			return MakeShared<FAtomSpatialVisualizer>(VisualizerParams);
		}

		if (Cast<UAtomRack>(Params.AtomRackInfo.AtomRack))
		{
			Runtime = FAtomRuntimeManager::Get()->GetAtomRuntime(Params.AtomRackInfo.AtomRuntimeID);
			if (Runtime.IsValid())
			{
				VisualizerParams.NumChannels = Runtime->GetMaxSources();
				VisualizerParams.AtomRuntimeID = Params.AtomRackInfo.AtomRuntimeID;
				VisualizerParams.AudioBus = nullptr;

				return MakeShared<FAtomSpatialVisualizer>(VisualizerParams);
			}
		}

		VisualizerParams.NumChannels = 128;
		VisualizerParams.AtomRuntimeID = Params.AudioBusInfo.AtomRuntimeID;
		VisualizerParams.AudioBus = nullptr;

		return MakeShared<FAtomSpatialVisualizer>(VisualizerParams);
	}
} // namespace

#undef LOCTEXT_NAMESPACE
