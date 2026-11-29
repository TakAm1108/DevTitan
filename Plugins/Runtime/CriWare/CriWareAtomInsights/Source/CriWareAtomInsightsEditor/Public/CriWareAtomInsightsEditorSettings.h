
#pragma once

#include "Engine/DeveloperSettings.h"

#include "AtomAudioSpectrogram.h"
#include "AtomAudioSpectrumAnalyzer.h"
#include "AtomSpatialVisualizer.h"
#include "Settings/AtomEventLogSettings.h"
#include "Settings/AtomSignalFlowSettings.h"
#include "Settings/AtomSoundDashboardSettings.h"

#include "CriWareAtomInsightsEditorSettings.generated.h"

UCLASS(config = EditorPerProjectUserSettings)
class CRIWAREATOMINSIGHTSEDITOR_API UCriWareAtomInsightsEditorSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UCriWareAtomInsightsEditorSettings();

	virtual FName GetCategoryName() const override;
	virtual FText GetSectionText() const override;
	virtual FText GetSectionDescription() const override;

	virtual void PostInitProperties() override;
	virtual void BeginDestroy() override;
	virtual void PostEditChangeChainProperty(struct FPropertyChangedChainEvent& PropertyChangedEvent) override;
	virtual void PostEditUndo() override;

	/** Whether to automatically set the first PIE client in Atom Insights World Filter. */
	UPROPERTY(Config, EditAnywhere, Category="World Filter")
	bool bWorldFilterDefaultsToFirstClient = false;

	/** Disable all non-command line trace channels apart from Atom, AtomMixer and Bookmark when starting a live monitoring/live trace. This will reduce the file size of snapshots/trace sessions while using Atom Insights. */
	UPROPERTY(Config, EditAnywhere, Category = "Trace Channels")
	bool bOnlyTraceAtomChannels = true;

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnOnlyTraceAtomChannelsPropertyChanged, const bool);
	FOnOnlyTraceAtomChannelsPropertyChanged OnOnlyTraceAtomChannelsPropertyChanged;

	/** Settings for analyzer rack spectrogram widget */
	UPROPERTY(EditAnywhere, config, Category = Spectrogram, meta = (ShowOnlyInnerProperties))
	FAtomSpectrogramRackUnitSettings SpectrogramSettings;

	/** Settings for analyzer rack spectrum analyzer widget */
	UPROPERTY(EditAnywhere, config, Category = SpectrumAnalyzer, meta = (ShowOnlyInnerProperties))
	FAtomSpectrumAnalyzerRackUnitSettings SpectrumAnalyzerSettings;

	/** Settings for the Event Log */
	UPROPERTY(EditAnywhere, config, Category = EventLog, meta = (ShowOnlyInnerProperties))
	FAtomEventLogSettings EventLogSettings;

	/** Settings for the Sound Dashboard */
	UPROPERTY(EditAnywhere, config, Category = SoundDashboard, meta = (ShowOnlyInnerProperties))
	FAtomSoundDashboardSettings SoundDashboardSettings;

	/** Settings for the Signal Flow Dashboard */
	UPROPERTY(EditAnywhere, config, Category = SignalFlow, meta = (ShowOnlyInnerProperties))
	FAtomSignalFlowSettings SignalFlowSettings;

	/** Settings for analyzer rack spatial visualizer widget */
	UPROPERTY(EditAnywhere, config, Category = SpatialVisualizer, meta = (ShowOnlyInnerProperties))
	FAtomSpatialVisualizerRackUnitSettings SpatialVisualizerSettings;

private:
	struct EditedEvent
	{
		FString* EventName = nullptr;
		int32 LogicalIndex = INDEX_NONE;
	};

	bool VerifyEventLogInput(const TDoubleLinkedList<FProperty*>::TDoubleLinkedListNode& ActiveMemberNode, FPropertyChangedChainEvent& PropertyChangedEvent);

	void RefreshEventFilter();
	bool VerifyCategoryEdit();
	bool VerifyCustomEventNameEdit(const FPropertyChangedChainEvent& PropertyChangedEvent, const FMapProperty* CategoryToEventMapProperty, const FSetProperty* EventNamesSetProperty);

	FString* GetEditedCategoryKey(const FPropertyChangedChainEvent& PropertyChangedEvent, const FMapProperty* CategoryToEventMapProperty) const;
	EditedEvent GetEditedEvent(const FPropertyChangedChainEvent& PropertyChangedEvent, const FSetProperty* EditedEventsSetProperty, const FAtomEventLogCustomEvents& Events) const;
	bool IsEventNameUnique(const FString& EditedEventName, const FString& EditedFilterCategory, const int32 EditedLogicalIndex) const;

	void ShowNotification(const FText& TitleText, const FText& SubText) const;

	FDelegateHandle OnRequestReadEventLogSettingsHandle;
	FDelegateHandle OnRequestWriteEventLogSettingsHandle;

	FDelegateHandle OnRequestReadSoundDashboardSettingsHandle;
	FDelegateHandle OnRequestWriteSoundDashboardSettingsHandle;

	FDelegateHandle OnRequestReadSignalFlowSettingsHandle;
	FDelegateHandle OnRequestWriteSignalFlowSettingsHandle;

	const TMap<FString, TSet<FString>> InBuiltAtomEventLogEventTypes;
};
