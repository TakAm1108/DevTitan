
#include "Views/AtomEventLogDashboardViewFactory.h"

#include "Features/IModularFeatures.h"

#include "CriWareAtomInsightsModule.h"
#include "AtomInsightsStyle.h"
#include "AtomEventLogEditorCommands.h"
#include "Messages/AtomEventLogTraceMessages.h"
#include "Providers/AtomEventLogTraceProvider.h"

#if !WITH_EDITOR
#include "AtomInsightsComponent.h"
#endif // !WITH_EDITOR

#ifdef GetTimeFormat
#undef GetTimeFormat
#endif

#define LOCTEXT_NAMESPACE "AtomInsightsEventLog"

// Standalone copy of CriWareCore's Atom::Trace::EventLog::ID string constants
// (Atom/Mixer/AtomMixerTrace.h declarations, Atom/Mixer/AtomMixerSourceManager.cpp values),
// kept here so this file can build against the "UnrealInsights" Program target, which cannot
// compile against CriWareCore (full Engine dependency, not Program-eligible).
// Only needed when CriWareCore isn't linked (see AtomInsightsTypes.h for the same pattern) -
// otherwise this collides with the real extern CRIWARECORE_API declarations.
#if WITH_ENGINE
#include "Atom/Mixer/AtomMixerTrace.h"
#else
namespace Atom::Trace::EventLog::ID
{
	const FString SoundStart = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_Playing", "Playing").ToString();
	const FString SoundStop = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_Stopped", "Stopped").ToString();

	const FString SoundVirtualized = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_Virtualize", "Virtualized").ToString();
	const FString SoundRealized = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_Realize", "Realized").ToString();

	const FString PlayRequestSoundHandle = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_PlayRequestedSoundHandle", "Play Request : Sound Handle").ToString();
	const FString StopRequestedSoundHandle = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_StopRequestedSoundHandle", "Stop Request : Sound Handle").ToString();

	const FString PlayRequestAtomComponent = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_PlayRequestedAtomComponent", "Play Request : Atom Component").ToString();
	const FString StopRequestAtomComponent = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_StopRequestedAtomComponent", "Stop Request : Atom Component").ToString();

	const FString PlayRequestOneShot = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_PlayRequestedOneShot", "Play Request : One shot").ToString();
	const FString PlayRequestSoundAtLocation = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_PlayRequestedSoundAtLocation", "Play Request : Sound at location").ToString();
	const FString PlayRequestSound2D = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_PlayRequested2DSound", "Play Request : Play Sound 2D").ToString();
	const FString PlayRequestSlateSound = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_PlayRequestedSlateSound", "Play Request : Slate Sound").ToString();

	const FString StopRequestActiveSound = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_StopRequestedActiveSound", "Stop Request : Active Sound").ToString();
	const FString StopRequestSoundsUsingResource = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_StopRequestedSoundsUsingResource", "Stop Request : Sounds using resource").ToString();
	const FString StopRequestConcurrency = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_StopRequestedConcurrency", "Stop Request : Concurrency").ToString();

	const FString PauseSoundRequested = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_PauseSoundRequested", "Paused").ToString();
	const FString ResumeSoundRequested = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_ResumeSoundRequested", "Resumed").ToString();

	const FString StopAllRequested = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_StopAllRequested", "Stop All").ToString();
	const FString FlushAtomRuntimeRequested = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_FlushAtomRuntimeRequested", "Flush Atom Runtime").ToString();

	const FString PlayFailedNotPlayable = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_PlayFailedNotPlayable", "Play Failed : Not playable").ToString();
	const FString PlayFailedOutOfRange = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_PlayFailedOutOfRange", "Play Failed : Out of range").ToString();
	const FString PlayFailedDebugFiltered = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_PlayFailedDebugFiltered", "Play Failed : Debug filtered").ToString();
	const FString PlayFailedConcurrency = NSLOCTEXT("AtomInsightsEventLog", "EventLogTraceMessage_PlayFailedConcurrency", "Play Failed : Concurrency").ToString();
}
#endif // WITH_ENGINE

namespace Atom::Insights
{
	/////////////////////////////////////////////////////////////////////////////////////////
	// AtomEventLogPrivate
	namespace AtomEventLogPrivate
	{
		const FAtomEventLogDashboardEntry& CastEntry(const IDashboardDataViewEntry& InData)
		{
			return static_cast<const FAtomEventLogDashboardEntry&>(InData);
		};

		FAtomEventLogDashboardEntry& CastEntry(IDashboardDataViewEntry& InData)
		{
			return static_cast<FAtomEventLogDashboardEntry&>(InData);
		};

		bool CanClearLog()
		{
#if WITH_EDITOR
			return true;
#else
			const TSharedPtr<const FAtomInsightsComponent> AtomInsightsComponent = FCriWareAtomInsightsModule::GetChecked().GetAtomInsightsComponent();

			return AtomInsightsComponent.IsValid() && AtomInsightsComponent->GetIsLiveSession();
#endif // WITH_EDITOR
		}

#if WITH_EDITOR
		bool TimestampIsInChunkMarkedToDelete(const double Timestamp)
		{
			FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();

			if (CacheManager.GetNumUsedChunks() != CacheManager.GetNumChunks())
			{
				// The cache is not full - no chunks are marked to delete
				return false;
			}

			const TOptional<uint32> NumChunksFromStart = CacheManager.TryGetNumChunksFromStartForTimestamp(Timestamp);
			return NumChunksFromStart.IsSet() && NumChunksFromStart.GetValue() == 0u;
		}
#endif // WITH_EDITOR

		const FString CategorySoundActivity = LOCTEXT("EventLogCategory_SoundActivity", "Sound Activity").ToString();
		const FString CategoryVirtualization = LOCTEXT("EventLogCategory_Virtualization", "Virtualization").ToString();
		const FString CategoryPlayRequests = LOCTEXT("EventLogCategory_PlayRequests", "Play Requests").ToString();
		const FString CategoryStopRequests = LOCTEXT("EventLogCategory_StopRequests", "Stop Requests").ToString();
		const FString CategoryPlayErrors = LOCTEXT("EventLogCategory_PlayErrors", "Play Errors").ToString();
		const FString CategoryMessages = LOCTEXT("EventLogCategory_Messages", "Messages").ToString();
		const FString CategoryCustom = LOCTEXT("EventLogCategory_Custom", "Custom").ToString();

		const FName CacheStatusColumnID = "CacheStatus";
		const FName MessageIDColumnID = "MessageID";
		const FName TimestampColumnID = "Timestamp";
		const FName PlayOrderColumnID = "PlayOrder";
		const FName EventColumnID = "Event";
		const FName AssetNameColumnID = "Asset";
		const FName ActorColumnID = "Actor";
		const FName CategoryColumnID = "Category";

		const FText ClearLogText = LOCTEXT("AtomEventLog_ClearLog_Text", "Clear Log");
		const FText ClearLogTooltipText = LOCTEXT("AtomEventLog_ClearLog_Tooltip", "Clears the event log for the currently selected world.");
	} // namespace AtomEventLogPrivate

	const TMap<FString, TSet<FString>> FAtomEventLogDashboardViewFactory::GetInitEventTypeFilters()
	{
		using namespace AtomEventLogPrivate;
		using namespace ::Atom::Trace::EventLog;

		return
		{
			{
				CategorySoundActivity,
				{
					ID::SoundStart,
					ID::SoundStop,
					ID::PauseSoundRequested,
					ID::ResumeSoundRequested
				}
			},

			{
				CategoryVirtualization,
				{
					ID::SoundVirtualized,
					ID::SoundRealized
				}
			},

			{
				CategoryPlayRequests,
				{
					ID::PlayRequestSoundHandle,
					ID::PlayRequestAtomComponent,
					ID::PlayRequestOneShot,
					ID::PlayRequestSoundAtLocation,
					ID::PlayRequestSound2D,
					ID::PlayRequestSlateSound
				}
			},

			{
				CategoryStopRequests,
				{
					ID::StopAllRequested,
					ID::StopRequestedSoundHandle,
					ID::StopRequestAtomComponent,
					ID::StopRequestActiveSound,
					ID::StopRequestSoundsUsingResource,
					ID::StopRequestConcurrency
				}
			},

			{
				CategoryPlayErrors,
				{
					ID::PlayFailedNotPlayable,
					ID::PlayFailedOutOfRange,
					ID::PlayFailedDebugFiltered,
					ID::PlayFailedConcurrency,
				}
			},

			{
				CategoryMessages,
				{
					ID::FlushAtomRuntimeRequested
				}
			},

			{
				CategoryCustom,
				{
					// Auto-populates with custom events from users which haven't been categorized 
				}
			}
		};
	}

	/////////////////////////////////////////////////////////////////////////////////////////
	// FAtomEventLogDashboardViewFactory
	FAtomEventLogDashboardViewFactory::FAtomEventLogDashboardViewFactory()
		: InitEventTypeFilters(GetInitEventTypeFilters())
	{
		using namespace AtomEventLogPrivate;

		FTraceModule& AtomInsightsTraceModule = static_cast<FTraceModule&>(FCriWareAtomInsightsModule::GetChecked().GetTraceModule());
		AtomInsightsTraceModule.OnAnalysisStarting.AddRaw(this, &FAtomEventLogDashboardViewFactory::OnAnalysisStarting);

		AtomEventLogTraceProvider = MakeShared<FAtomEventLogTraceProvider>();

		AtomInsightsTraceModule.AddTraceProvider(AtomEventLogTraceProvider);

		Providers = TArray<TSharedPtr<FTraceProviderBase>>
		{
			AtomEventLogTraceProvider
		};

		SortByColumn = TimestampColumnID;
		SortMode = EColumnSortMode::Ascending;

		FAtomEventLogEditorCommands::Register();
		BindCommands();

#if WITH_EDITOR
		FAtomEventLogSettings::OnReadSettings.AddRaw(this, &FAtomEventLogDashboardViewFactory::OnReadEditorSettings);
		FAtomEventLogSettings::OnWriteSettings.AddRaw(this, &FAtomEventLogDashboardViewFactory::OnWriteEditorSettings);

		FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();
		CacheManager.OnChunkOverwritten.AddRaw(this, &FAtomEventLogDashboardViewFactory::OnCacheChunkOverwritten);
#endif // WITH_EDITOR
	}

	FAtomEventLogDashboardViewFactory::~FAtomEventLogDashboardViewFactory()
	{
		if (FModuleManager::Get().IsModuleLoaded("CriWareAtomInsights") && IModularFeatures::Get().IsModularFeatureAvailable(TraceServices::ModuleFeatureName))
		{
			FTraceModule& TraceModule = static_cast<FTraceModule&>(FCriWareAtomInsightsModule::GetChecked().GetTraceModule());
			TraceModule.OnAnalysisStarting.RemoveAll(this);
		}

#if WITH_EDITOR
		FAtomEventLogSettings::OnReadSettings.RemoveAll(this);
		FAtomEventLogSettings::OnWriteSettings.RemoveAll(this);

		if (FModuleManager::Get().IsModuleLoaded("CriWareAtomInsights"))
		{
			FAtomInsightsCacheManager& CacheManager = ICriWareAtomInsightsModule::GetChecked().GetCacheManager();
			CacheManager.OnChunkOverwritten.RemoveAll(this);
		}
#endif // WITH_EDITOR

		FAtomEventLogEditorCommands::Unregister();
	}

	void FAtomEventLogDashboardViewFactory::BindCommands()
	{
		CommandList = MakeShared<FUICommandList>();

		const FAtomEventLogEditorCommands& Commands = FAtomEventLogEditorCommands::Get();

		CommandList->MapAction(Commands.GetResetInspectTimestampCommand(), FExecuteAction::CreateLambda([this]() { ResetInspectTimestamp(); }));

#if WITH_EDITOR
		CommandList->MapAction(Commands.GetBrowseCommand(), FExecuteAction::CreateLambda([this]() { BrowseToAsset(); }));
		CommandList->MapAction(Commands.GetEditCommand(), FExecuteAction::CreateLambda([this]() { OpenAsset(); }));

		CommandList->MapAction(
			Commands.GetAutoStopCachingWhenLastInCacheCommand(),
			FExecuteAction::CreateLambda([this]() { AutoStopCachingMode = EAutoStopCachingMode::WhenInLastChunk; }),
			FCanExecuteAction(),
			FIsActionChecked::CreateLambda([this]() { return AutoStopCachingMode == EAutoStopCachingMode::WhenInLastChunk; }));

		CommandList->MapAction(
			Commands.GetAutoStopCachingOnInspectCommand(),
			FExecuteAction::CreateLambda([this]() { AutoStopCachingMode = EAutoStopCachingMode::OnInspect; }),
			FCanExecuteAction(),
			FIsActionChecked::CreateLambda([this]() { return AutoStopCachingMode == EAutoStopCachingMode::OnInspect; }));

		CommandList->MapAction(
			Commands.GetAutoStopCachingDisabledCommand(),
			FExecuteAction::CreateLambda([this]() { AutoStopCachingMode = EAutoStopCachingMode::Never; }),
			FCanExecuteAction(),
			FIsActionChecked::CreateLambda([this]() { return AutoStopCachingMode == EAutoStopCachingMode::Never; }));
#endif // WITH_EDITOR
	}

	void FAtomEventLogDashboardViewFactory::ResetInspectTimestamp()
	{
		FocusedItem.Reset();
		bAutoScroll = true;
		if (FilteredEntriesListView.IsValid())
		{
			FilteredEntriesListView->ClearSelection();
			FilteredEntriesListView->ClearHighlightedItems();
		}

		FCriWareAtomInsightsModule& AtomInsightsModule = FCriWareAtomInsightsModule::GetChecked();
		AtomInsightsModule.GetTimingViewExtender().ResetMessageProcessType();
	}

	FName FAtomEventLogDashboardViewFactory::GetName() const
	{
		return "EventLog";
	}

	FText FAtomEventLogDashboardViewFactory::GetDisplayName() const
	{
		return LOCTEXT("AtomDashboard_AtomEventLog_Name", "Event Log");
	}

	EDefaultDashboardTabStack FAtomEventLogDashboardViewFactory::GetDefaultTabStack() const
	{
		return EDefaultDashboardTabStack::Log;
	}

	FSlateIcon FAtomEventLogDashboardViewFactory::GetIcon() const
	{
		return FSlateStyle::Get().CreateIcon("AtomInsights.Icon.Log");
	}

	FReply FAtomEventLogDashboardViewFactory::OnDataRowKeyInput(const FGeometry& Geometry, const FKeyEvent& KeyEvent) const
	{
		return (CommandList && CommandList->ProcessCommandBindings(KeyEvent)) ? FReply::Handled() : FReply::Unhandled();
	}

	TSharedRef<SWidget> FAtomEventLogDashboardViewFactory::MakeWidget(TSharedRef<SDockTab> OwnerTab, const FSpawnTabArgs& SpawnTabArgs)
	{
		FCriWareAtomInsightsModule& AtomInsightsModule = FCriWareAtomInsightsModule::GetChecked();
		AtomInsightsModule.GetTimingViewExtender().OnTimingViewTimeMarkerChanged.AddSP(this, &FAtomEventLogDashboardViewFactory::OnTimingViewTimeMarkerChanged);

		if (!DashboardWidget.IsValid())
		{
			DashboardWidget = FTraceTableDashboardViewFactory::MakeWidget(OwnerTab, SpawnTabArgs);

			if (FilteredEntriesListView.IsValid())
			{
				FilteredEntriesListView->SetSelectionMode(ESelectionMode::SingleToggle);
				FilteredEntriesListView->OnMouseWheelDetected.AddSP(this, &FAtomEventLogDashboardViewFactory::OnUpdateAutoScroll);
			}

			if (HeaderRowWidget.IsValid())
			{
				VisibleColumnsSettingsMenu = MakeShared<FVisibleColumnsSettingsMenu<FAtomEventLogVisibleColumns>>(HeaderRowWidget.ToSharedRef(), FAtomEventLogVisibleColumns());

				VisibleColumnsSettingsMenu->OnVisibleColumnsSettingsUpdated.AddSPLambda(this, []()
				{
#if WITH_EDITOR
					FAtomEventLogSettings::OnRequestWriteSettings.Broadcast();
#endif // WITH_EDITOR	
				});
			}
		}

#if WITH_EDITOR
		// Read the editor settings after the widget has been created
		FAtomEventLogSettings::OnRequestReadSettings.Broadcast();
#endif // WITH_EDITOR

		return DashboardWidget->AsShared();
	}

	void FAtomEventLogDashboardViewFactory::RefreshFilteredEntriesListView()
	{
		FTraceObjectTableDashboardViewFactory::RefreshFilteredEntriesListView();

		if (!FilteredEntriesListView.IsValid())
		{
			return;
		}

		if (FilteredEntriesListView->IsUserScrolling())
		{
			return;
		}

		const TSharedPtr<IDashboardDataViewEntry> FocusedItemShared = FocusedItem.Pin();
		if (FocusedItemShared.IsValid())
		{
			FilteredEntriesListView->RequestScrollIntoView(FocusedItemShared);
		}
		else if (bAutoScroll)
		{
			if (SortMode == EColumnSortMode::Ascending)
			{
				FilteredEntriesListView->ScrollToBottom();
			}
			else if (SortMode == EColumnSortMode::Descending)
			{
				FilteredEntriesListView->ScrollToTop();
			}
		}
	}

	void FAtomEventLogDashboardViewFactory::ProcessEntries(FTraceTableDashboardViewFactory::EProcessReason Reason)
	{
		using namespace AtomEventLogPrivate;

		const FString FilterString = GetSearchFilterText().ToString();
		FTraceTableDashboardViewFactory::FilterEntries<FAtomEventLogTraceProvider>([this, &FilterString](const IDashboardDataViewEntry& Entry)
		{
			UpdateCustomEventLogFilters(Entry);

			const FAtomEventLogDashboardEntry& EventLogEntry = static_cast<const FAtomEventLogDashboardEntry&>(Entry);

			const FEventLogFilterID* FilterID = EventFilterTypes.Find(EventLogEntry.EventName);

			const bool bPassesEventTypeFilter = FilterID ? PassesEventTypeFilter(*FilterID) : true;

			if (bPassesEventTypeFilter)
			{
				if (FilterString.IsNumeric() && LexToString(EventLogEntry.PlayOrder).Equals(FilterString))
				{
					return true;
				}
				else if (EventLogEntry.GetDisplayName().ToString().Contains(FilterString) || EventLogEntry.ActorLabel.Contains(FilterString))
				{
					return true;
				}
			}

			return false;
		});

#if WITH_EDITOR
		if (Reason == EProcessReason::EntriesUpdated && FilteredEntriesListView.IsValid())
		{
			// Reset bCacheStatusIsDirty flag to push icon update to the UI
			for (const TSharedPtr<IDashboardDataViewEntry>& Entry : FilteredEntriesListView->GetItems())
			{
				if (!Entry.IsValid())
				{
					continue;
				}

				FAtomEventLogDashboardEntry& EventLogEntry = CastEntry(*Entry);
				if (EventLogEntry.CachedState == EAtomEventCacheState::NextToBeDeleted)
				{
					EventLogEntry.bCacheStatusIsDirty = false;
				}
				else
				{
					// Only the earliest items in the list will be marked as NextToBeDeleted - no need to process anymore items
					break;
				}
			}
		}
#endif // WITH_EDITOR
	}

	const TMap<FName, FTraceTableDashboardViewFactory::FColumnData>& FAtomEventLogDashboardViewFactory::GetColumns() const
	{
		using namespace AtomEventLogPrivate;

		auto CreateColumnData = [this]()
		{
			FAtomEventLogVisibleColumns VisibleColumns;
			if (VisibleColumnsSettingsMenu.IsValid())
			{
				VisibleColumnsSettingsMenu->WriteToSettings(VisibleColumns);
			}

			return TMap<FName, FTraceTableDashboardViewFactory::FColumnData>
			{
#if WITH_EDITOR
				{
					CacheStatusColumnID,
					{
						FText::GetEmpty(),
						[](const IDashboardDataViewEntry& InData) { return FText::GetEmpty(); }, /* GetDisplayValue */
						[](const IDashboardDataViewEntry& InData) -> FName
						{
							return FName("AtomInsights.Icon.EventLog.MarkedForDelete");
						},
						!VisibleColumns.GetIsVisible(CacheStatusColumnID) /* bDefaultHidden */,
						0.075f /* FillWidth */,
						HAlign_Center /* Alignment */,
						[this](const IDashboardDataViewEntry& InData) -> FLinearColor /* GetIconColor */
						{
							const FAtomEventLogDashboardEntry& Entry = CastEntry(InData);

							switch (Entry.CachedState)
							{
								case EAtomEventCacheState::NextToBeDeleted:
									return Entry.bCacheStatusIsDirty ? FLinearColor::Transparent : FLinearColor::White;
								default:
									break;
							}

							return FLinearColor::Transparent;
						},
						[](const IDashboardDataViewEntry& InData) -> FText /* GetIconTooltip */
						{
							const FAtomEventLogDashboardEntry& Entry = CastEntry(InData);

							switch (Entry.CachedState)
							{
								case EAtomEventCacheState::NextToBeDeleted:
									return LOCTEXT("AtomEventLog_NextToBeDeleted", "This event has been marked for deletion the next time the cache is full.");
								default:
									break;
							}

							return FText::GetEmpty();
						}
					}
				},
#endif // WITH_EDITOR
				{
					MessageIDColumnID,
					{
						LOCTEXT("AtomEventLog_MessageIDColumnDisplayName", "ID"),
						[](const IDashboardDataViewEntry& InData) { return FText::AsNumber(CastEntry(InData).MessageID); },
						nullptr /* GetIconName */,
						!VisibleColumns.GetIsVisible(MessageIDColumnID) /* bDefaultHidden */,
						0.1f /* FillWidth */
					}
				},
				{
					TimestampColumnID,
					{
						LOCTEXT("AtomEventLog_TimestampColumnDisplayName", "Timestamp"),
						[this](const IDashboardDataViewEntry& InData) { return FText::AsNumber(GetTimestampRelativeToAnalysisStart(CastEntry(InData).Timestamp), FSlateStyle::Get().GetTimeFormat()); },
						nullptr /* GetIconName */,
						!VisibleColumns.GetIsVisible(TimestampColumnID) /* bDefaultHidden */,
						0.15f /* FillWidth */
					}
				},
				{
					PlayOrderColumnID,
					{
						LOCTEXT("AtomEventLog_PlayOrderColumnDisplayName", "Play Order"),
						[](const IDashboardDataViewEntry& InData)
						{ 
							const uint32 PlayOrder = AtomEventLogPrivate::CastEntry(InData).PlayOrder;
							if (PlayOrder == INDEX_NONE)
							{
								return FText::GetEmpty();
							}

							return FText::AsNumber(AtomEventLogPrivate::CastEntry(InData).PlayOrder);
						},
						nullptr /* GetIconName */,
						!VisibleColumns.GetIsVisible(PlayOrderColumnID) /* bDefaultHidden */,
						0.15f /* FillWidth */
					}
				},
				{
					EventColumnID,
					{
						LOCTEXT("AtomEventLog_EventColumnDisplayName", "Event"),
						[](const IDashboardDataViewEntry& InData) { return FText::FromString(CastEntry(InData).EventName); },
						nullptr /* GetIconName */,
						!VisibleColumns.GetIsVisible(EventColumnID) /* bDefaultHidden */,
						0.2f  /* FillWidth */
					}
				},
				{
					AssetNameColumnID,
					{
						LOCTEXT("AtomEventLog_AssetColumnDisplayName", "Asset"),
						[](const IDashboardDataViewEntry& InData) { return CastEntry(InData).GetDisplayName(); },
						[](const IDashboardDataViewEntry& InData) -> FName
						{
							const FAtomEventLogDashboardEntry& Entry = CastEntry(InData);

							switch (Entry.Category)
							{
								case EAtomEventLogSoundCategory::SoundCue:
									return FName("AtomInsights.Icon.SoundDashboard.SoundCue");
								case EAtomEventLogSoundCategory::SoundWave:
									return FName("AtomInsights.Icon.SoundDashboard.SoundWave");
								case EAtomEventLogSoundCategory::ExternalSource:
									return FName("AtomInsights.Icon.SoundDashboard.MetaSound");
								case EAtomEventLogSoundCategory::ProceduralSource:
									return FName("AtomInsights.Icon.SoundDashboard.ProceduralSource");

								case EAtomEventLogSoundCategory::None:
								default:
									break;
							}

							return NAME_None;
						},
						!VisibleColumns.GetIsVisible(AssetNameColumnID) /* bDefaultHidden */,
						0.3f  /* FillWidth */
					}
				},
				{
					ActorColumnID,
					{
						LOCTEXT("AtomEventLog_ActorColumnDisplayName", "Actor"),
						[](const IDashboardDataViewEntry& InData) { return FText::FromString(CastEntry(InData).ActorLabel); },
						[](const IDashboardDataViewEntry& InData) -> FName
						{
							return CastEntry(InData).ActorIconName;
						},
						!VisibleColumns.GetIsVisible(ActorColumnID) /* bDefaultHidden */,
						0.3f  /* FillWidth */
					}
				},
				{
					CategoryColumnID,
					{
						LOCTEXT("AtomEventLog_CategoryColumnDisplayName", "Category"),
						[](const IDashboardDataViewEntry& InData) { return FText::FromString(CastEntry(InData).CategoryName); },
						nullptr /* GetIconName */,
						!VisibleColumns.GetIsVisible(CategoryColumnID) /* bDefaultHidden */,
						0.3f  /* FillWidth */
					}
				}
			};
		};

		static const TMap<FName, FTraceTableDashboardViewFactory::FColumnData> ColumnData = CreateColumnData();
		return ColumnData;
	}

	void FAtomEventLogDashboardViewFactory::SortTable()
	{
		using namespace AtomEventLogPrivate;

		auto SortByMessageID = [](const FAtomEventLogDashboardEntry& First, const FAtomEventLogDashboardEntry& Second)
		{
			return First.MessageID < Second.MessageID;
		};

		auto SortByTimestamp = [&SortByMessageID](const FAtomEventLogDashboardEntry& First, const FAtomEventLogDashboardEntry& Second)
		{
			const double ComparisonDiff = First.Timestamp - Second.Timestamp;

			if (FMath::IsNearlyZero(ComparisonDiff, UE_KINDA_SMALL_NUMBER))
			{
				return SortByMessageID(First, Second);
			}

			return ComparisonDiff < 0.0;
		};

		SortByPredicate(SortByTimestamp);
	}

	bool FAtomEventLogDashboardViewFactory::IsColumnSortable(const FName& ColumnId) const
	{
		using namespace AtomEventLogPrivate;

		return ColumnId == TimestampColumnID;
	}

	void FAtomEventLogDashboardViewFactory::OnHiddenColumnsListChanged()
	{
		if (VisibleColumnsSettingsMenu.IsValid())
		{
			VisibleColumnsSettingsMenu->OnHiddenColumnsListChanged();
		}
	}

	TSharedPtr<SWidget> FAtomEventLogDashboardViewFactory::CreateFilterBarButtonWidget()
	{
		if (!FilterBarButton.IsValid())
		{
			CreateFilterBarWidget();
			FilterBarButton = SBasicFilterBar<FEventLogFilterID>::MakeAddFilterButton(StaticCastSharedPtr<SAudioFilterBar<FEventLogFilterID>>(FilterBar).ToSharedRef()).ToSharedPtr();
		}

		return FilterBarButton;
	}

	TSharedRef<SWidget> FAtomEventLogDashboardViewFactory::CreateFilterBarWidget()
	{
		using namespace AtomEventLogPrivate;

		if (!FilterBar.IsValid())
		{
			TArray<TSharedRef<FFilterBase<FEventLogFilterID>>> Filters;

			for (const auto& [Category, EventTypes] : InitEventTypeFilters)
			{
				const TSharedPtr<FFilterCategory>& FilterCategory = FilterCategories.FindOrAdd(Category, MakeShared<FFilterCategory>(FText::FromString(Category), FText::GetEmpty()));
				for (const FString& EventType : EventTypes)
				{
					Filters.Add(CreateNewEventFilterType(FilterCategory, EventType));
				}
			}
			
			SAssignNew(FilterBar, SAudioFilterBar<FEventLogFilterID>)
			.CustomFilters(Filters)
			.UseSectionsForCategories(false)
			.Visibility(EVisibility::Collapsed) // Filter bar buttons intentionally hidden in UI
			.OnFilterChanged_Lambda([this, Filters]()
			{
				UpdateFilterReason = EProcessReason::FilterUpdated;
			});
		}

		return FilterBar.ToSharedRef();
	}

	TSharedRef<SWidget> FAtomEventLogDashboardViewFactory::CreateSettingsButtonWidget()
	{
		if (!SettingsAreaWidget.IsValid())
		{
#if WITH_EDITOR
			constexpr FLinearColor StatTitleColor(1.0f, 1.0f, 1.0f, 0.5f);
#endif // WITH_EDITOR

			SAssignNew(SettingsAreaWidget, SHorizontalBox)
			
#if WITH_EDITOR
			// Cache paused icon
			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			.AutoWidth()
			[
				SNew(SButton)
				.ButtonStyle(&FAppStyle::Get().GetWidgetStyle<FButtonStyle>("SimpleButton"))
				.ToolTipText(LOCTEXT("AtomEventLog_CacheStats_PausedTooltip", "Caching has been paused - Atom Insights is no longer collecting data from the current session.\n\nClick/ESC to resume."))
				.Visibility_Lambda([]()
				{
					FCriWareAtomInsightsModule& AtomInsightsModule = FCriWareAtomInsightsModule::GetChecked();
					return AtomInsightsModule.GetTimingViewExtender().GetMessageCacheAndProcessingStatus() == ECacheAndProcess::None ? EVisibility::Visible : EVisibility::Hidden;
				})
				.OnClicked_Lambda([this]()
				{
					ResetInspectTimestamp();
					return FReply::Handled();
				})
				[
					SNew(SImage)
					.Image(FSlateStyle::Get().GetBrush("AtomInsights.Icon.Pause"))
					.ColorAndOpacity(StatTitleColor)
					.DesiredSizeOverride(FVector2D(16.0f, 16.0f))
				]
			]

			// Cache stats
			+ SHorizontalBox::Slot()
			.Padding(4.0f, 0.0f, 0.0f, 0.0f)
			.VAlign(VAlign_Center)
			.AutoWidth()
			[
				SNew(STextBlock)
				.Justification(ETextJustify::Center)
				.ColorAndOpacity(StatTitleColor)
				.Text(LOCTEXT("AtomEventLog_CacheStats_Title", "Cache Size: "))
			]

			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			.AutoWidth()
			[
				SNew(STextBlock)
				.Justification(ETextJustify::Center)
				.Text_Lambda([]()
				{
					FAtomInsightsCacheManager& CacheManager = FCriWareAtomInsightsModule::GetChecked().GetCacheManager();
					const float CacheSizeMb = static_cast<float>(CacheManager.GetUsedCacheSize()) / 1000000.0f;
					const float MaxCacheSizeMb = static_cast<float>(CacheManager.GetMaxCacheSize()) / 1000000.0f;

					return FText::Format(LOCTEXT("AtomEventLog_CacheStats_Memory", "{0} / {1}")
										, FText::AsNumber(CacheSizeMb, FSlateStyle::Get().GetMemoryFormat())
										, FSlateStyle::Get().FormatMemoryAsMegabytes(MaxCacheSizeMb));
				})
			]

			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			.AutoWidth()
			[
				SNew(STextBlock)
				.Justification(ETextJustify::Center)
				.ColorAndOpacity(StatTitleColor)
				.Text(LOCTEXT("AtomEventLog_CacheStats_Duration", " : Duration: "))
			]

			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			.AutoWidth()
			[
				SNew(STextBlock)
				.Justification(ETextJustify::Center)
				.Text_Lambda([]()
				{
					FAtomInsightsCacheManager& CacheManager = FCriWareAtomInsightsModule::GetChecked().GetCacheManager();
					const float CacheDuration = CacheManager.GetCacheDuration();

					return FText::Format(LOCTEXT("AtomEventLog_CacheStats_DurationValue", "{0}s")
										, FText::AsNumber(CacheDuration, FSlateStyle::Get().GetShortTimeFormat()));
				})
			]
#endif // WITH_EDITOR

			// Clear log Button
			+ SHorizontalBox::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Center)
			.AutoWidth()
			.Padding(15.0f, 0.0f, 6.0f, 0.0f)
			[
				SNew(SButton)
				.ButtonStyle(&FAppStyle::Get().GetWidgetStyle<FButtonStyle>("SimpleButton"))
				.ToolTipText(AtomEventLogPrivate::ClearLogTooltipText)
				.IsEnabled_Lambda([]()
				{
					return AtomEventLogPrivate::CanClearLog();
				})
				.OnClicked_Lambda([this]()
				{
					ClearActiveAtomRuntimeEntries();

					return FReply::Handled();
				})
				[
					SNew(SBox)
					[
						SNew(SHorizontalBox)
						// Clear log icon
						+ SHorizontalBox::Slot()
						.VAlign(VAlign_Center)
						.AutoWidth()
						[
							SNew(SImage)
							.Image(FSlateStyle::Get().GetBrush("AtomInsights.Icon.ClearLog"))
						]
						// Clear log text
						+ SHorizontalBox::Slot()
						.VAlign(VAlign_Center)
						.AutoWidth()
						.Padding(6.0f, 1.0f, 0.0f, 0.0f)
						[
							SNew(STextBlock)
							.Justification(ETextJustify::Center)
							.Text(AtomEventLogPrivate::ClearLogText)
						]
					]
				]
			]

			// Settings button
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(2.0f, 0.0f, 0.0f, 0.0f)
			.HAlign(HAlign_Right)
			[
				FTraceObjectTableDashboardViewFactory::CreateSettingsButtonWidget()
			];
		}

		return SettingsAreaWidget.ToSharedRef();
	}

	TSharedRef<SWidget> FAtomEventLogDashboardViewFactory::OnGetSettingsMenuContent()
	{
		FMenuBuilder MenuBuilder(false /*bShouldCloseWindowAfterMenuSelection*/, CommandList);

		MenuBuilder.BeginSection("AtomEventLogSettingActions", LOCTEXT("AtomEventLog_Settings_HeaderText", "Settings"));
		{
			// Visible columns
			MenuBuilder.AddSubMenu
			(
				LOCTEXT("AtomEventLog_Settings_VisibleColumns", "Visible Columns"),
				LOCTEXT("AtomEventLog_Settings_VisibleColumnsTooltip", "Show/hide columns"),
				FNewMenuDelegate::CreateRaw(this, &FAtomEventLogDashboardViewFactory::BuildVisibleColumnsMenuContent)
			);

#if WITH_EDITOR
			// Auto-stop monitoring
			MenuBuilder.AddSubMenu
			(
				LOCTEXT("AtomEventLog_Settings_AutoStopCaching", "Automatically Stop Caching"),
				LOCTEXT("AtomEventLog_Settings_AutoStopCachingTooltip", "Choose if/how the event log automatically stops caching when inspecting an event."),
				FNewMenuDelegate::CreateRaw(this, &FAtomEventLogDashboardViewFactory::BuildAutoStopCachingMenuContent)
			);
#endif // WITH_EDITOR
		}

		MenuBuilder.EndSection();

		return MenuBuilder.MakeWidget();
	}

	FText FAtomEventLogDashboardViewFactory::OnGetSettingsMenuToolTip()
	{
		return LOCTEXT("AtomEventLog_Settings_TooltipText", "Event log settings");
	}

	TSharedPtr<SWidget> FAtomEventLogDashboardViewFactory::OnConstructContextMenu()
	{
		constexpr bool bShouldCloseWindowAfterMenuSelection = true;
		FMenuBuilder MenuBuilder(bShouldCloseWindowAfterMenuSelection, CommandList);

#if WITH_EDITOR
		const FAtomEventLogEditorCommands& Commands = FAtomEventLogEditorCommands::Get();

		MenuBuilder.BeginSection("EventLogDashboardActions", LOCTEXT("EventLogDashboard_Actions_HeaderText", "Editor Options"));
		{
			MenuBuilder.AddMenuEntry(Commands.GetBrowseCommand(), NAME_None, TAttribute<FText>(), TAttribute<FText>(), FSlateStyle::Get().CreateIcon("AtomInsights.Icon.SoundDashboard.Browse"));
			MenuBuilder.AddMenuEntry(Commands.GetEditCommand(), NAME_None, TAttribute<FText>(), TAttribute<FText>(), FSlateStyle::Get().CreateIcon("AtomInsights.Icon.SoundDashboard.Edit"));
		}

		MenuBuilder.EndSection();

		MenuBuilder.AddSeparator();
#endif // WITH_EDITOR

		MenuBuilder.AddMenuEntry(
			AtomEventLogPrivate::ClearLogText,
			AtomEventLogPrivate::ClearLogTooltipText,
			FSlateStyle::Get().CreateIcon("AtomInsights.Icon.ClearLog"),
			FUIAction(
				FExecuteAction::CreateSP(this, &FAtomEventLogDashboardViewFactory::ClearActiveAtomRuntimeEntries),
				FCanExecuteAction::CreateLambda([]()
				{
					return AtomEventLogPrivate::CanClearLog();
				})
			)
		);

		return MenuBuilder.MakeWidget();
	}

	void FAtomEventLogDashboardViewFactory::ClearActiveAtomRuntimeEntries()
	{
		if (AtomEventLogTraceProvider.IsValid())
		{
			AtomEventLogTraceProvider->ClearActiveAtomRuntimeEntries();
			DataViewEntries.Reset();

			if (FilteredEntriesListView.IsValid())
			{
				RefreshFilteredEntriesListView();
			}
		}
	}

	void FAtomEventLogDashboardViewFactory::OnUpdateAutoScroll()
	{
		if (!FilteredEntriesListView.IsValid())
		{
			return;
		}

		const TArrayView<const TSharedPtr<IDashboardDataViewEntry>> FilteredItems = FilteredEntriesListView->GetItems();
		const int32 NumItems = FilteredItems.Num();
		if (NumItems == 0)
		{
			return;
		}

		if (SortMode == EColumnSortMode::Ascending)
		{
			bAutoScroll = FilteredEntriesListView->IsItemVisible(FilteredItems[NumItems - 1]);
		}
		else if (SortMode == EColumnSortMode::Descending)
		{
			bAutoScroll = FilteredEntriesListView->IsItemVisible(FilteredItems[0]);
		}
	}

	double FAtomEventLogDashboardViewFactory::GetTimestampRelativeToAnalysisStart(const double Timestamp) const
	{
		return Timestamp - BeginTimestamp;
	}

	void FAtomEventLogDashboardViewFactory::OnSelectionChanged(TSharedPtr<IDashboardDataViewEntry> SelectedItem, ESelectInfo::Type SelectInfo)
	{
		using namespace AtomEventLogPrivate;

		if (!FilteredEntriesListView.IsValid())
		{
			return;
		}

		if (!SelectedItem.IsValid())
		{
			ResetInspectTimestamp();
			return;
		}

		FocusedItem = SelectedItem;

		const FAtomEventLogDashboardEntry& SelectedEventLogEntry = CastEntry(*SelectedItem);
		if (SelectedEventLogEntry.PlayOrder == INDEX_NONE)
		{
			FilteredEntriesListView->ClearHighlightedItems();
		}
		else
		{
			for (const TSharedPtr<IDashboardDataViewEntry>& Entry : DataViewEntries)
			{
				if (!Entry.IsValid())
				{
					continue;
				}

				FilteredEntriesListView->SetItemHighlighted(Entry, CastEntry(*Entry).PlayOrder == SelectedEventLogEntry.PlayOrder);
			}
		}

		if (SelectInfo != ESelectInfo::Type::Direct)
		{
			FCriWareAtomInsightsModule& AtomInsightsModule = FCriWareAtomInsightsModule::GetChecked();
			AtomInsightsModule.GetTimingViewExtender().SetTimeMarker(SelectedEventLogEntry.Timestamp, ESystemControllingTimeMarker::EventLog);
		}
	}

	void FAtomEventLogDashboardViewFactory::OnListViewScrolled(double InScrollOffset)
	{
		if (!FilteredEntriesListView.IsValid())
		{
			return;
		}

		if (FilteredEntriesListView->IsUserScrolling())
		{
			OnUpdateAutoScroll();
		}
	}

	void FAtomEventLogDashboardViewFactory::OnFinishedScrolling()
	{
		if (FilteredEntriesListView.IsValid() && FilteredEntriesListView->GetNumItemsBeingObserved() > 0)
		{
			const TSharedPtr<IDashboardDataViewEntry> FocusedItemShared = FocusedItem.Pin();
			
			// Only set a focused item if the user has previously focused on a row
			if (FocusedItemShared.IsValid())
			{
				for (const TSharedPtr<IDashboardDataViewEntry>& Entry : FilteredEntriesListView->GetItems())
				{
					if (FilteredEntriesListView->IsItemVisible(Entry))
					{
						FocusedItem = Entry;
						break;
					}
				}
			}
		}
	}

	const FTableRowStyle* FAtomEventLogDashboardViewFactory::GetRowStyle() const
	{
		return &FSlateStyle::Get().GetWidgetStyle<FTableRowStyle>("AtomInsights.TreeDashboard.TableViewRow");
	}

	void FAtomEventLogDashboardViewFactory::OnAnalysisStarting(const double Timestamp)
	{
#if WITH_EDITOR
		BeginTimestamp = Timestamp - GStartTime;
#else
		BeginTimestamp = 0.0;
#endif // WITH_EDITOR
	}

	void FAtomEventLogDashboardViewFactory::UpdateCustomEventLogFilters(const IDashboardDataViewEntry& Entry)
	{
		using namespace AtomEventLogPrivate;

		const FAtomEventLogDashboardEntry& EventLogEntry = CastEntry(Entry);

		if (!EventFilterTypes.Contains(EventLogEntry.EventName))
		{
			CreateFilterBarWidget();

			const TSharedPtr<FFilterCategory>& CustomCategory = FilterCategories.FindOrAdd(CategoryCustom, MakeShared<FFilterCategory>(FText::FromString(CategoryCustom), FText::GetEmpty()));
			FilterBar->AddFilter(CreateNewEventFilterType(CustomCategory, EventLogEntry.EventName));
		}
	}

	TSharedRef<FAtomEventLogFilter> FAtomEventLogDashboardViewFactory::CreateNewEventFilterType(const TSharedPtr<FFilterCategory>& FilterCategory, const FString& EventType)
	{
		static FEventLogFilterID FilterID = 0;

		TSharedPtr<FAtomEventLogFilter> Filter = MakeShared<FAtomEventLogFilter>(FilterID,
																				   EventType,
																				   FText::FromString(EventType),
																				   NAME_None,
																				   FText::GetEmpty(),
																				   FLinearColor::MakeRandomColor(),
																				   FilterCategory);
		EventFilterTypes.Add(EventType, FilterID++);
		return Filter.ToSharedRef();
	}

	bool FAtomEventLogDashboardViewFactory::PassesEventTypeFilter(const FEventLogFilterID EventLogID) const
	{
		if (!FilterBar.IsValid())
		{
			return true;
		}

		TSharedPtr<TFilterCollection<FEventLogFilterID>> ActiveFilters = FilterBar->GetAllActiveFilters();
		
		if (!ActiveFilters.IsValid() || ActiveFilters->Num() == 0)
		{
			return true;
		}
		
		for (int32 FilterIndex = 0; FilterIndex < ActiveFilters->Num(); ++FilterIndex)
		{
			if (ActiveFilters->GetFilterAtIndex(FilterIndex)->PassesFilter(EventLogID))
			{
				return true;
			}
		}

		return false;
	}

	void FAtomEventLogDashboardViewFactory::BuildVisibleColumnsMenuContent(FMenuBuilder& MenuBuilder)
	{
		if (VisibleColumnsSettingsMenu.IsValid())
		{
			VisibleColumnsSettingsMenu->BuildVisibleColumnsMenuContent(MenuBuilder);
		}
	}

	void FAtomEventLogDashboardViewFactory::BuildAutoStopCachingMenuContent(FMenuBuilder& MenuBuilder)
	{
		const FAtomEventLogEditorCommands& Commands = FAtomEventLogEditorCommands::Get();

		MenuBuilder.AddMenuEntry(Commands.GetAutoStopCachingWhenLastInCacheCommand());
		MenuBuilder.AddMenuEntry(Commands.GetAutoStopCachingOnInspectCommand());
		MenuBuilder.AddMenuEntry(Commands.GetAutoStopCachingDisabledCommand());
	}

	void FAtomEventLogDashboardViewFactory::SortByPredicate(TFunctionRef<bool(const FAtomEventLogDashboardEntry&, const FAtomEventLogDashboardEntry&)> Predicate)
	{
		using namespace AtomEventLogPrivate;

		auto SortDashboardEntries = [this](const TSharedPtr<IDashboardDataViewEntry>& First, const TSharedPtr<IDashboardDataViewEntry>& Second, TFunctionRef<bool(const FAtomEventLogDashboardEntry&, const FAtomEventLogDashboardEntry&)> Predicate)
		{
			return Predicate(CastEntry(*First), CastEntry(*Second));
		};

		if (SortMode == EColumnSortMode::Ascending)
		{
			DataViewEntries.Sort([&SortDashboardEntries, &Predicate](const TSharedPtr<IDashboardDataViewEntry>& A, const TSharedPtr<IDashboardDataViewEntry>& B)
			{
				return SortDashboardEntries(A, B, Predicate);
			});
		}
		else if (SortMode == EColumnSortMode::Descending)
		{
			DataViewEntries.Sort([&SortDashboardEntries, &Predicate](const TSharedPtr<IDashboardDataViewEntry>& A, const TSharedPtr<IDashboardDataViewEntry>& B)
			{
				return SortDashboardEntries(B, A, Predicate);
			});
		}
	}

#if WITH_EDITOR
	void FAtomEventLogDashboardViewFactory::OnReadEditorSettings(const FAtomEventLogSettings& InSettings)
	{
		if (FilterBar.IsValid())
		{
			RemoveDeletedCustomEvents(InSettings.CustomCategoriesToEvents);
			AddNewCustomEvents(InSettings.CustomCategoriesToEvents);

			CachedCustomEventSettings = InSettings.CustomCategoriesToEvents;
			
			RefreshFilterBarFromSettings(InSettings.EventFilters);
		}

		if (VisibleColumnsSettingsMenu.IsValid())
		{
			VisibleColumnsSettingsMenu->ReadFromSettings(InSettings.VisibleColumns);
		}
	}

	void FAtomEventLogDashboardViewFactory::OnWriteEditorSettings(FAtomEventLogSettings& OutSettings)
	{
		if (FilterBar.IsValid())
		{
			TSharedPtr<TFilterCollection<FEventLogFilterID>> ActiveFilters = FilterBar->GetAllActiveFilters();

			if (!ActiveFilters.IsValid() || ActiveFilters->Num() == 0)
			{
				OutSettings.EventFilters.Empty();
			}
			else
			{
				for (const auto& [EventName, FilterID] : EventFilterTypes)
				{
					if (PassesEventTypeFilter(FilterID))
					{
						OutSettings.EventFilters.Add(EventName);
					}
					else
					{
						OutSettings.EventFilters.Remove(EventName);
					}
				}
			}
		}

		if (VisibleColumnsSettingsMenu.IsValid())
		{
			VisibleColumnsSettingsMenu->WriteToSettings(OutSettings.VisibleColumns);
		}
	}

	void FAtomEventLogDashboardViewFactory::OnCacheChunkOverwritten(const double NewCacheStartTimestamp)
	{
		if (IsInGameThread())
		{
			UpdateCacheMessageProcessMethod();
		}
		else
		{
			ExecuteOnGameThread(TEXT("FAtomEventLogDashboardViewFactory::UpdateCacheMessageProcessMethod"), [this] { UpdateCacheMessageProcessMethod(); });
		}
	}

	void FAtomEventLogDashboardViewFactory::RemoveDeletedCustomEvents(const TMap<FString, FAtomEventLogCustomEvents>& CustomEventsFromSettings)
	{
		if (!FilterBar.IsValid())
		{
			return;
		}

		// Run through our cached custom events, remove any that are not in the settings
		for (const auto& [CachedCategory, CachedEventTypes] : CachedCustomEventSettings)
		{
			// Can be null if the category has been deleted
			const FAtomEventLogCustomEvents* FoundEventTypesFromSettingsCategory = CustomEventsFromSettings.Find(CachedCategory);

			int32 NumRemoved = 0;
			for (const FString& CachedEvent : CachedEventTypes.EventNames)
			{
				if (FoundEventTypesFromSettingsCategory == nullptr || !FoundEventTypesFromSettingsCategory->EventNames.Contains(CachedEvent))
				{
					// The category or event has been destroyed, remove it here
					EventFilterTypes.Remove(CachedEvent);
					NumRemoved++;

					if (const TSharedPtr<FFilterBase<FEventLogFilterID>> Filter = FilterBar->GetFilter(CachedEvent))
					{
						FilterBar->DeleteFromFilter(Filter.ToSharedRef());
					}
				}
			}

			// If every event in this category has been deleted, remove the category too
			if (NumRemoved == CachedEventTypes.EventNames.Num())
			{
				if (const TSharedPtr<FFilterCategory>* FilterCategory = FilterCategories.Find(CachedCategory))
				{
					FilterBar->DeleteCategory(FilterCategory->ToSharedRef());
					FilterCategories.Remove(CachedCategory);
				}
			}
		}
	}

	void FAtomEventLogDashboardViewFactory::AddNewCustomEvents(const TMap<FString, FAtomEventLogCustomEvents>& CustomEventsFromSettings)
	{
		if (!FilterBar.IsValid())
		{
			return;
		}

		// Run through all of the events in the settings - detect any new ones and add them to the filter
		for (const auto& [SettingsCategoryName, SettingsEventTypes] : CustomEventsFromSettings)
		{
			if (SettingsEventTypes.EventNames.IsEmpty())
			{
				// Do not re-add the category if the event name collection is empty
				continue;
			}

			// Can be null if the category does not exist yet
			const FAtomEventLogCustomEvents* FoundEventTypesFromCachedCategory = CachedCustomEventSettings.Find(SettingsCategoryName);

			// Find the category if it exists, or create a new one if it doesn't
			const TSharedPtr<FFilterCategory>& FilterCategory = FilterCategories.FindOrAdd(SettingsCategoryName, MakeShared<FFilterCategory>(FText::FromString(SettingsCategoryName), FText::GetEmpty()));

			for (const FString& SettingsEvent : SettingsEventTypes.EventNames)
			{
				if (FoundEventTypesFromCachedCategory == nullptr || !FoundEventTypesFromCachedCategory->EventNames.Contains(SettingsEvent))
				{
					// This is a new category or event, add the event to the filter
					FilterBar->AddFilter(CreateNewEventFilterType(FilterCategory, SettingsEvent));
				}
			}
		}
	}

	void FAtomEventLogDashboardViewFactory::RefreshFilterBarFromSettings(const TSet<FString>& EventFilters)
	{
		if (!FilterBar.IsValid())
		{
			return;
		}

		if (EventFilters.IsEmpty())
		{
			FilterBar->RemoveAllFilters();
		}
		else
		{
			for (const auto& [EventName, FilterID] : EventFilterTypes)
			{
				const bool bFilterIsActive = EventFilters.Contains(EventName);
				FilterBar->SetFilterCheckState(FilterBar->GetFilter(EventName), bFilterIsActive ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
			}
		}
	}
#endif // WITH_EDITOR

	void FAtomEventLogDashboardViewFactory::OnTimingViewTimeMarkerChanged(double InTimeMarker)
	{
		using namespace AtomEventLogPrivate;

#if WITH_EDITOR
		FCriWareAtomInsightsModule& AtomInsightsModule = FCriWareAtomInsightsModule::GetChecked();

		if (AutoStopCachingMode == EAutoStopCachingMode::OnInspect)
		{
			AtomInsightsModule.GetTimingViewExtender().StopCachingAndProcessingNewMessages();
			bAutoScroll = false;
		}
		else if (AutoStopCachingMode == EAutoStopCachingMode::WhenInLastChunk)
		{
			if (TimestampIsInChunkMarkedToDelete(InTimeMarker))
			{
				AtomInsightsModule.GetTimingViewExtender().StopCachingAndProcessingNewMessages();
				bAutoScroll = false;
			}
			else if (AtomInsightsModule.GetTimingViewExtender().GetMessageCacheAndProcessingStatus() != ECacheAndProcess::None)
			{
				AtomInsightsModule.GetTimingViewExtender().StopProcessingNewMessages();
			}
		}
		else
		{
			AtomInsightsModule.GetTimingViewExtender().StopProcessingNewMessages();
		}
#endif // WITH_EDITOR

		bAutoScroll = false;

		if (!FilteredEntriesListView.IsValid())
		{
			return;
		}

		// We assume the data entries are in timestamp order (earliest to latest)
		for (int32 Index = 0; Index < DataViewEntries.Num(); ++Index)
		{
			const TSharedPtr<IDashboardDataViewEntry>& Entry = DataViewEntries[Index];
			if (!Entry.IsValid())
			{
				continue;
			}

			const FAtomEventLogDashboardEntry& EventLogEntry = CastEntry(*Entry);
			if (EventLogEntry.Timestamp == InTimeMarker)
			{
				FilteredEntriesListView->SetSelection(Entry);
				break;
			}
			else if (EventLogEntry.Timestamp > InTimeMarker)
			{
				const int32 SelectedIndex = Index - 1;
				if (SelectedIndex < 0)
				{
					FilteredEntriesListView->ClearSelection();
				}
				else
				{
					FilteredEntriesListView->SetSelection(DataViewEntries[SelectedIndex]);
				}

				break;
			}
			// If we've reached the last entry, the timemarker must be beyond the final entry
			// Select the last entry in the list in this case
			else if (Index == DataViewEntries.Num() - 1)
			{
				FilteredEntriesListView->SetSelection(Entry);
			}
		}
	}

	void FAtomEventLogDashboardViewFactory::UpdateCacheMessageProcessMethod()
	{
		using namespace AtomEventLogPrivate;

#if WITH_EDITOR
		if (AutoStopCachingMode != EAutoStopCachingMode::WhenInLastChunk || !FilteredEntriesListView.IsValid())
		{
			return;
		}

		FCriWareAtomInsightsModule& AtomInsightsModule = FCriWareAtomInsightsModule::GetChecked();
		if (AtomInsightsModule.GetTimingViewExtender().GetMessageCacheAndProcessingStatus() != ECacheAndProcess::CacheLatestNoProcess)
		{
			return;
		}

		const TArray<TSharedPtr<IDashboardDataViewEntry>>& SelectedItems = FilteredEntriesListView->GetSelectedItems();
		if (SelectedItems.Num() == 0 || !SelectedItems[0].IsValid())
		{
			return;
		}

		const FAtomEventLogDashboardEntry& SelectedEventLogEntry = CastEntry(*SelectedItems[0]);

		if (TimestampIsInChunkMarkedToDelete(SelectedEventLogEntry.Timestamp))
		{
			AtomInsightsModule.GetTimingViewExtender().StopCachingAndProcessingNewMessages();

			if (FilteredEntriesListView->IsItemVisible(SelectedItems[0]))
			{
				// Make sure the selected row remains visible if the top of the cache is removed
				FocusedItem = SelectedItems[0];
			}
		}
#endif // WITH_EDITOR
	}

} // namespace

#undef LOCTEXT_NAMESPACE
