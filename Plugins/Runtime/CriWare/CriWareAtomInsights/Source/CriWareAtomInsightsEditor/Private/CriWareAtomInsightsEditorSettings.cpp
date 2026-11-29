
#include "CriWareAtomInsightsEditorSettings.h"

#include "CriWareAtomInsightsLog.h"
#include "Framework/Notifications/NotificationManager.h"
#include "Views/AtomEventLogDashboardViewFactory.h"
#include "Widgets/Notifications/SNotificationList.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(CriWareAtomInsightsEditorSettings)

#define LOCTEXT_NAMESPACE "UCriWareAtomInsightsEditorSettings"

namespace CriWareAtomInsightsEditorSettingsPrivate
{
	FString CreateUniqueName(const FString& DefaultName, TFunctionRef<bool(const FString&)> IsUniqueNameCheck)
	{
		FString NewName = DefaultName;

		for (int NumTries = 1; NumTries < TNumericLimits<int32>::Max(); ++NumTries)
		{
			if (IsUniqueNameCheck(NewName))
			{
				return NewName;
			}

			NewName = DefaultName + TEXT(" ") + FString::FromInt(NumTries);
		}

		// unable to create new name
		return FString();
	}
}

UCriWareAtomInsightsEditorSettings::UCriWareAtomInsightsEditorSettings()
	: InBuiltAtomEventLogEventTypes(Atom::Insights::FAtomEventLogDashboardViewFactory::GetInitEventTypeFilters())
{
}

FName UCriWareAtomInsightsEditorSettings::GetCategoryName() const
{
	return "CriWare";
}

FText UCriWareAtomInsightsEditorSettings::GetSectionText() const
{
	return LOCTEXT("CriWareAtomInsightsEditorSettings_SectionText", "ADX Atom Insights (Editor)");
}

FText UCriWareAtomInsightsEditorSettings::GetSectionDescription() const
{
	return LOCTEXT("CriWareAtomInsightsEditorSettings_SectionDesc", "Configure ADX Atom Insights editor settings.");
}

void UCriWareAtomInsightsEditorSettings::PostInitProperties()
{
	Super::PostInitProperties();

	OnRequestReadEventLogSettingsHandle = FAtomEventLogSettings::OnRequestReadSettings.AddLambda([this](){ FAtomEventLogSettings::OnReadSettings.Broadcast(EventLogSettings); });
	OnRequestWriteEventLogSettingsHandle = FAtomEventLogSettings::OnRequestWriteSettings.AddLambda([this]()
	{
		FAtomEventLogSettings::OnWriteSettings.Broadcast(EventLogSettings);
		SaveConfig();
	});

	OnRequestReadSoundDashboardSettingsHandle = FAtomSoundDashboardSettings::OnRequestReadSettings.AddLambda([this](){ FAtomSoundDashboardSettings::OnReadSettings.Broadcast(SoundDashboardSettings); });
	OnRequestWriteSoundDashboardSettingsHandle = FAtomSoundDashboardSettings::OnRequestWriteSettings.AddLambda([this]()
	{
		FAtomSoundDashboardSettings::OnWriteSettings.Broadcast(SoundDashboardSettings);
		SaveConfig();
	});

	OnRequestReadSignalFlowSettingsHandle = FAtomSignalFlowSettings::OnRequestReadSettings.AddLambda([this]()
	{
		FAtomSignalFlowSettings::OnReadSettings.Broadcast(SignalFlowSettings);
	});

	OnRequestWriteSignalFlowSettingsHandle = FAtomSignalFlowSettings::OnRequestWriteSettings.AddLambda([this]()
	{
		FAtomSignalFlowSettings::OnWriteSettings.Broadcast(SignalFlowSettings);
		SaveConfig();
	});
}

void UCriWareAtomInsightsEditorSettings::BeginDestroy()
{
	Super::BeginDestroy();

	FAtomEventLogSettings::OnRequestReadSettings.Remove(OnRequestReadEventLogSettingsHandle);
	FAtomEventLogSettings::OnRequestWriteSettings.Remove(OnRequestWriteEventLogSettingsHandle);

	FAtomSoundDashboardSettings::OnRequestReadSettings.Remove(OnRequestReadSoundDashboardSettingsHandle);
	FAtomSoundDashboardSettings::OnRequestWriteSettings.Remove(OnRequestWriteSoundDashboardSettingsHandle);

	FAtomSignalFlowSettings::OnRequestReadSettings.Remove(OnRequestReadSignalFlowSettingsHandle);
	FAtomSignalFlowSettings::OnRequestWriteSettings.Remove(OnRequestWriteSignalFlowSettingsHandle);
}

void UCriWareAtomInsightsEditorSettings::PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent)
{
	Super::PostEditChangeChainProperty(PropertyChangedEvent);

	if (PropertyChangedEvent.Property == nullptr)
	{
		return;
	}

	const TDoubleLinkedList<FProperty*>::TDoubleLinkedListNode* ActiveMemberNode = PropertyChangedEvent.PropertyChain.GetActiveMemberNode();

	if (ActiveMemberNode == nullptr || ActiveMemberNode->GetValue() == nullptr)
	{
		return;
	}

	if (ActiveMemberNode->GetValue()->GetFName() == GET_MEMBER_NAME_CHECKED(UCriWareAtomInsightsEditorSettings, bOnlyTraceAtomChannels))
	{
		OnOnlyTraceAtomChannelsPropertyChanged.Broadcast(bOnlyTraceAtomChannels);
	}

	if (ActiveMemberNode->GetValue()->GetFName() == GET_MEMBER_NAME_CHECKED(UCriWareAtomInsightsEditorSettings, EventLogSettings))
	{
		if (VerifyEventLogInput(*ActiveMemberNode, PropertyChangedEvent))
		{
			FAtomEventLogSettings::OnReadSettings.Broadcast(EventLogSettings);
		}
	}

	if (ActiveMemberNode->GetValue()->GetFName() == GET_MEMBER_NAME_CHECKED(UCriWareAtomInsightsEditorSettings, SoundDashboardSettings))
	{
		FAtomSoundDashboardSettings::OnReadSettings.Broadcast(SoundDashboardSettings);
	}

	if (ActiveMemberNode->GetValue()->GetFName() == GET_MEMBER_NAME_CHECKED(UCriWareAtomInsightsEditorSettings, SignalFlowSettings))
	{
		FAtomSignalFlowSettings::OnReadSettings.Broadcast(SignalFlowSettings);
	}
}

void UCriWareAtomInsightsEditorSettings::PostEditUndo()
{
	Super::PostEditUndo();

	FAtomEventLogSettings::OnReadSettings.Broadcast(EventLogSettings);
	FAtomSoundDashboardSettings::OnReadSettings.Broadcast(SoundDashboardSettings);
	FAtomSignalFlowSettings::OnReadSettings.Broadcast(SignalFlowSettings);
}

bool UCriWareAtomInsightsEditorSettings::VerifyEventLogInput(const TDoubleLinkedList<FProperty*>::TDoubleLinkedListNode& ActiveMemberNode, FPropertyChangedChainEvent& PropertyChangedEvent)
{
	check(ActiveMemberNode.GetValue() != nullptr);

	const TDoubleLinkedList<FProperty*>::TDoubleLinkedListNode* CustomCategoryNode = ActiveMemberNode.GetNextNode();

	if (CustomCategoryNode == nullptr
		|| CustomCategoryNode->GetValue() == nullptr
		|| CustomCategoryNode->GetValue()->GetFName() != GET_MEMBER_NAME_CHECKED(FAtomEventLogSettings, CustomCategoriesToEvents))
	{
		// This change is not related to custom events - no need to verify anything
		return true;
	}

	if ((PropertyChangedEvent.ChangeType & EPropertyChangeType::ArrayRemove)
		|| (PropertyChangedEvent.ChangeType & EPropertyChangeType::ArrayClear))
	{
		// If the operation is a delete, no need to verify any new event names
		// We will want to auto-remove any events still cached in the event filter
		RefreshEventFilter();
		return true;
	}

	const TDoubleLinkedList<FProperty*>::TDoubleLinkedListNode* CustomEventsNode = CustomCategoryNode->GetNextNode();
	if (CustomEventsNode
		&& CustomEventsNode->GetValue()
		&& CustomEventsNode->GetValue()->GetFName() == GET_MEMBER_NAME_CHECKED(FAtomEventLogCustomEvents, EventNames))
	{
		return VerifyCustomEventNameEdit(PropertyChangedEvent, CastField<FMapProperty>(CustomCategoryNode->GetValue()), CastField<FSetProperty>(CustomEventsNode->GetValue()));
	}
	else
	{
		return VerifyCategoryEdit();
	}
}

void UCriWareAtomInsightsEditorSettings::RefreshEventFilter()
{
	// If custom events have been removed, we want to remove them from the event filter too
	TArray<FString> FiltersToRemove;

	for (TSet<FString>::TConstIterator It = EventLogSettings.EventFilters.CreateConstIterator(); It; ++It)
	{
		bool bFoundMatch = false;

		// Check custom categories
		for (const auto& [FilterCategory, CustomEvents] : EventLogSettings.CustomCategoriesToEvents)
		{
			if (CustomEvents.EventNames.Contains(*It))
			{
				bFoundMatch = true;
				break;
			}
		}

		if (!bFoundMatch)
		{
			// Now check the in-built Event Types in Atom Insights
			for (const auto& [FilterCategory, InBuiltEvents] : InBuiltAtomEventLogEventTypes)
			{
				if (InBuiltEvents.Contains(*It))
				{
					bFoundMatch = true;
					break;
				}
			}
		}

		if (!bFoundMatch)
		{
			// This event filter no longer exists - mark it as being removed
			FiltersToRemove.Add(*It);
		}
	}

	for (const FString& FilterToRemove : FiltersToRemove)
	{
		EventLogSettings.EventFilters.Remove(FilterToRemove);
	}
}

bool UCriWareAtomInsightsEditorSettings::VerifyCategoryEdit()
{
	using namespace CriWareAtomInsightsEditorSettingsPrivate;

	// TMap will already check to ensure there are no duplicate Keys
	// If we detect an empty field, try to create a unique default name to replace them
	const FString EmptyCategoryName = FString();
	if (FAtomEventLogCustomEvents* Events = EventLogSettings.CustomCategoriesToEvents.Find(EmptyCategoryName))
	{
		// Create a unique category name if the category is empty
		const FString NewCategoryName = CreateUniqueName(TEXT("New Category"), [this](const FString& NameToCheck)
		{
			return !EventLogSettings.CustomCategoriesToEvents.Contains(NameToCheck);
		});

		// CreateUniqueName() should be able to create a name for the new category - warn and return out if this has failed
		ensureMsgf(!NewCategoryName.IsEmpty(), TEXT("Failed to create a unique name for edited custom Atom Event Log category"));
		if (NewCategoryName.IsEmpty())
		{
			return false;
		}

		// Move the events into the newly named category - delete the empty one
		EventLogSettings.CustomCategoriesToEvents.Add(NewCategoryName, MoveTemp(*Events));
		EventLogSettings.CustomCategoriesToEvents.Remove(EmptyCategoryName);
	}

	return true;
}

bool UCriWareAtomInsightsEditorSettings::VerifyCustomEventNameEdit(const FPropertyChangedChainEvent& PropertyChangedEvent, const FMapProperty* CategoryToEventMapProperty, const FSetProperty* EventNamesSetProperty)
{
	using namespace CriWareAtomInsightsEditorSettingsPrivate;

	// All events need to have unique names - including the in-built event names in the event log
	// Check both the custom event names and the in built event names for any duplicates, and update the name if found
	// Also - do not allow empty event names, auto-generate a unique name in this case

	FString* EditedCategoryName = GetEditedCategoryKey(PropertyChangedEvent, CategoryToEventMapProperty);
	if (EditedCategoryName == nullptr)
	{
		return false;
	}

	FAtomEventLogCustomEvents* Events = EventLogSettings.CustomCategoriesToEvents.Find(*EditedCategoryName);
	if (Events == nullptr)
	{
		UE_LOG(LogCriWareAtomInsights, Warning, TEXT("Could not find category with name %ls in EventLogSettings.CustomCategoriesToEvents"), **EditedCategoryName);
		return false;
	}

	const EditedEvent EditedEvent = GetEditedEvent(PropertyChangedEvent, EventNamesSetProperty, *Events);
	if (EditedEvent.EventName == nullptr)
	{
		return false;
	}

	// We have found the event - now validate that it is unique and not empty - edit if neccessary
	if (EditedEvent.EventName->IsEmpty() || !IsEventNameUnique(*EditedEvent.EventName, *EditedCategoryName, EditedEvent.LogicalIndex))
	{
		const FString NewEventName = CreateUniqueName(EditedEvent.EventName->IsEmpty() ? TEXT("New Event") : *EditedEvent.EventName,
		[this, &EditedCategoryName, &EditedEvent](const FString& NameToCheck)
		{
			return IsEventNameUnique(NameToCheck, *EditedCategoryName, EditedEvent.LogicalIndex);
		});

		// CreateUniqueName() should be able to create a name for the new event - warn and return out if this has failed
		ensureMsgf(!NewEventName.IsEmpty(), TEXT("Failed to create a unique name for edited custom Atom Event Log event"));
		if (NewEventName.IsEmpty())
		{
			return false;
		}

		if (!EditedEvent.EventName->IsEmpty())
		{
			static const FTextFormat SubTextFormat = FTextFormat::FromString(TEXT("{0} {1}"));
			const FText SubText = FText::Format(SubTextFormat, LOCTEXT("CriWareAtomInsightsEditorSettings_DuplicateCustomNameSubtext", "Duplicate names are not allowed. The event name has been changed to : "), FText::FromString(NewEventName));

			// This was a event name duplication fail - notify the user that the event name is being changed
			ShowNotification(LOCTEXT("CriWareAtomInsightsEditorSettings_DuplicateCustomName", "Event name already exists in the Event Log."), SubText);
		}

		// Update the set with the new name and delete the old one
		Events->EventNames.Remove(*EditedEvent.EventName);
		Events->EventNames.Add(NewEventName);
	}

	return true;
}

FString* UCriWareAtomInsightsEditorSettings::GetEditedCategoryKey(const FPropertyChangedChainEvent& PropertyChangedEvent, const FMapProperty* CategoryToEventMapProperty) const
{
	ensureMsgf(CategoryToEventMapProperty, TEXT("Invalid FMapProperty* CategoryToEventMapProperty passed in"));
	if (CategoryToEventMapProperty == nullptr)
	{
		return nullptr;
	}

	// First find the specific event that has been edited using the CategoryToEventMapProperty
	FScriptMapHelper MapHelper(CategoryToEventMapProperty, CategoryToEventMapProperty->ContainerPtrToValuePtr<void>(&EventLogSettings));
	const int32 ContainerIndex = PropertyChangedEvent.GetArrayIndex(GET_MEMBER_NAME_CHECKED(FAtomEventLogSettings, CustomCategoriesToEvents).ToString());
	const int32 MapIndex = MapHelper.FindInternalIndex(ContainerIndex);

	if (!MapHelper.IsValidIndex(MapIndex))
	{
		UE_LOG(LogCriWareAtomInsights, Warning, TEXT("Detected invalid index in CustomCategoriesToEvents TMap when trying to validate custom event log edit"));
		return nullptr;
	}

	FString* EditedCategoryName = reinterpret_cast<FString*>(MapHelper.GetKeyPtr(MapIndex));
	ensure(EditedCategoryName);
	return EditedCategoryName;
}

UCriWareAtomInsightsEditorSettings::EditedEvent UCriWareAtomInsightsEditorSettings::GetEditedEvent(const FPropertyChangedChainEvent& PropertyChangedEvent, const FSetProperty* EditedEventsSetProperty, const FAtomEventLogCustomEvents& Events) const
{
	ensureMsgf(EditedEventsSetProperty, TEXT("Invalid FSetProperty* EditedEventsSetProperty passed in"));
	if (EditedEventsSetProperty == nullptr)
	{
		return { nullptr };
	}

	FScriptSetHelper SetHelper(EditedEventsSetProperty, EditedEventsSetProperty->ContainerPtrToValuePtr<void>(&Events));

	if (PropertyChangedEvent.ChangeType & EPropertyChangeType::ArrayAdd)
	{
		// If the change is an add action, we cannot rely on GetArrayIndex to return the correct index
		// Newly added elements will be empty - locate the index via this method
		for (FScriptSetHelper::FIterator Iterator = SetHelper.CreateIterator(); Iterator; ++Iterator)
		{
			FString* EventName = reinterpret_cast<FString*>(SetHelper.GetElementPtr(Iterator));
			ensure(EventName);

			if (EventName && EventName->IsEmpty())
			{
				return { EventName, Iterator.GetLogicalIndex() };
			}
		}

		UE_LOG(LogCriWareAtomInsights, Warning, TEXT("Could not locate newly added event name element in EventNames set"));
		return { nullptr };
	}
	else
	{
		const int32 EditedEventIndex = PropertyChangedEvent.GetArrayIndex(GET_MEMBER_NAME_CHECKED(FAtomEventLogCustomEvents, EventNames).ToString());
		const int32 SetIndex = SetHelper.FindInternalIndex(EditedEventIndex);
		if (!SetHelper.IsValidIndex(SetIndex))
		{
			UE_LOG(LogCriWareAtomInsights, Warning, TEXT("Detected invalid index in EventNames TSet when trying to validate custom event log edit"));
			return { nullptr };
		}

		FString* EventName = reinterpret_cast<FString*>(SetHelper.GetElementPtr(SetIndex));
		ensure(EventName);

		if (EventName)
		{
			return { EventName, EditedEventIndex };
		}
	}

	return { nullptr };
}

bool UCriWareAtomInsightsEditorSettings::IsEventNameUnique(const FString& EditedEventName, const FString& EditedFilterCategory, const int32 EditedLogicalIndex) const
{
	if (EditedEventName.IsEmpty() || EditedFilterCategory.IsEmpty() || EditedLogicalIndex == INDEX_NONE)
	{
		return false;
	}

	// Check custom categories
	for (const auto& [FilterCategory, CustomEvents] : EventLogSettings.CustomCategoriesToEvents)
	{
		if (CustomEvents.EventNames.Contains(EditedEventName))
		{
			if (EditedFilterCategory == FilterCategory)
			{
				const int32 FoundEventIndex = CustomEvents.EventNames.Array().IndexOfByKey(EditedEventName);
				if (FoundEventIndex != INDEX_NONE && FoundEventIndex == EditedLogicalIndex)
				{
					// This is the value currently being edited, skip
					continue;
				}
			}

			// This is a duplicate
			return false;
		}
	}

	// Now check the in-built Event Types in Atom Insights
	for (const auto& [FilterCategory, InBuiltEvents] : InBuiltAtomEventLogEventTypes)
	{
		if (InBuiltEvents.Contains(EditedEventName))
		{
			// No need to check if this is the value edited - users cannot edit in-built categories
			// This is a duplicate
			return false;
		}
	}

	return true;
}

void UCriWareAtomInsightsEditorSettings::ShowNotification(const FText& TitleText, const FText& SubText) const
{
	// Show floating notification
	FNotificationInfo Info(TitleText);

	Info.SubText = SubText;
	Info.bFireAndForget = true;
	Info.FadeOutDuration = 1.0f;
	Info.ExpireDuration = 4.0f;

	FSlateNotificationManager::Get().AddNotification(Info);
}

#undef LOCTEXT_NAMESPACE
