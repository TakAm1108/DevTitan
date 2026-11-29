
#include "CriWareAtomInsightsSettings.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(CriWareAtomInsightsSettings)

#if WITH_EDITOR
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#endif // WITH_EDITOR

FString UCriWareAtomInsightsSettings::GetAtomInsightsConfigFilename()
{
#if WITH_EDITOR
	const FName ConfigName = UCriWareAtomInsightsSettings::StaticClass()->ClassConfigName;
	return FConfigCacheIni::GetDestIniFilename(*ConfigName.ToString(), nullptr, *FPaths::EngineEditorSettingsDir());
#else
	return GetConfigFilename(GetMutableDefault<UCriWareAtomInsightsSettings>());
#endif
}

#if WITH_EDITOR
FText UCriWareAtomInsightsSettings::GetSectionText() const
{
	return NSLOCTEXT("UCriWareAtomInsightsSettings", "SectionText", "Atom Insights");
}

void UCriWareAtomInsightsSettings::PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent)
{
	Super::PostEditChangeChainProperty(PropertyChangedEvent);

	const TDoubleLinkedList<FProperty*>::TDoubleLinkedListNode* const ActiveMemberNode = PropertyChangedEvent.PropertyChain.GetActiveMemberNode();
	if (ActiveMemberNode == nullptr || ActiveMemberNode->GetValue() == nullptr)
	{
		return;
	}

	SavePropertyToConfigFile(ActiveMemberNode->GetValue());
}

void UCriWareAtomInsightsSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	// MemberProperty is null when triggered via Reset to Defaults whilst ChangeType is unspecified, so check for both cases
	if (PropertyChangedEvent.MemberProperty == nullptr ||
		PropertyChangedEvent.ChangeType == EPropertyChangeType::ResetToDefault ||
		PropertyChangedEvent.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(UCriWareAtomInsightsSettings, CacheSettings))
	{
		SaveCacheSettings();
	}
}
#endif

void UCriWareAtomInsightsSettings::SaveCacheSettings()
{
	const FProperty* const CacheSettingProperty = UCriWareAtomInsightsSettings::StaticClass()->FindPropertyByName(GET_MEMBER_NAME_CHECKED(UCriWareAtomInsightsSettings, CacheSettings));
	ensure(CacheSettingProperty);

	SavePropertyToConfigFile(CacheSettingProperty);

	FAtomCacheSettings::OnCacheSizeSettingsChanged.Broadcast();
}

void UCriWareAtomInsightsSettings::SavePropertyToConfigFile(const FProperty* const PropertyToSave)
{
	if (PropertyToSave == nullptr)
	{
		return;
	}

	// Save setting to config file
	UpdateSinglePropertyInConfigFile(PropertyToSave, GetAtomInsightsConfigFilename());
}
