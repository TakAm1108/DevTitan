
#include "Settings/AtomSignalFlowSettings.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AtomSignalFlowSettings)

#if WITH_EDITOR
FAtomSignalFlowSettings::FOnReadSignalFlowSettings FAtomSignalFlowSettings::OnReadSettings;
FAtomSignalFlowSettings::FOnWriteSignalFlowSettings FAtomSignalFlowSettings::OnWriteSettings;
FAtomSignalFlowSettings::FOnRequestReadSignalFlowSettings FAtomSignalFlowSettings::OnRequestReadSettings;
FAtomSignalFlowSettings::FOnRequestWriteSignalFlowSettings FAtomSignalFlowSettings::OnRequestWriteSettings;
#endif // WITH_EDITOR

bool FAtomSignalFlowNodeDetailFilterSettings::GetParameterIsVisible(const Atom::Insights::ESignalFlowNodeDetailParam Param) const
{
	using namespace Atom::Insights;

	switch (Param)
	{
		case ESignalFlowNodeDetailParam::Amplitude:
			return bAmplitude;

		case ESignalFlowNodeDetailParam::Volume:
			return bVolume;

		case ESignalFlowNodeDetailParam::Pitch:
			return bPitch;

		case ESignalFlowNodeDetailParam::LPFFreq:
			return bLPFFreq;

		case ESignalFlowNodeDetailParam::HPFFreq:
			return bHPFFreq;

		case ESignalFlowNodeDetailParam::Priority:
			return bPriority;

		case ESignalFlowNodeDetailParam::Distance:
			return bDistance;

		case ESignalFlowNodeDetailParam::Attenuation:
			return bDistanceOcclusionAttenuation;

		case ESignalFlowNodeDetailParam::RelativeRenderCost:
			return bRelativeRenderCost;

		case ESignalFlowNodeDetailParam::SendOutputVolume:
			return bSendOutputVolume;

		case ESignalFlowNodeDetailParam::AudioComponentName:
			return bAudioComponentName;

		default:
			ensureMsgf(false, TEXT("Unrecognized ESignalFlowNodeDetailParam value"));
			break;
	}

	return false;
}

int32 FAtomSignalFlowNodeDetailFilterSettings::GetNumVisibleParams(const TSet<Atom::Insights::ESignalFlowNodeDetailParam>& IgnoredParams /* = TSet<Atom::Insights::ESignalFlowNodeDetailParam>()*/) const
{
	using namespace Atom::Insights;

	int32 NumVisibleParams = 0;

	const int32 NumFilters = static_cast<int32>(ESignalFlowNodeDetailParam::MAX);
	for (uint8 FilterID = 0u; FilterID < NumFilters; ++FilterID)
	{
		const ESignalFlowNodeDetailParam ParamType = static_cast<ESignalFlowNodeDetailParam>(FilterID);
		if (!IgnoredParams.Contains(ParamType) && GetParameterIsVisible(ParamType))
		{
			NumVisibleParams++;
		}
	}

	return NumVisibleParams;
}

ECheckBoxState FAtomSignalFlowNodeDetailFilterSettings::GetShowAllNodeDetailFiltersCheckboxState() const
{
	using namespace Atom::Insights;

	const int32 NumVisibleParams = GetNumVisibleParams();

	if (NumVisibleParams == 0)
	{
		return ECheckBoxState::Unchecked;
	}

	const int32 NumFilters = static_cast<int32>(ESignalFlowNodeDetailParam::MAX);
	if (NumVisibleParams == NumFilters)
	{
		return ECheckBoxState::Checked;
	}

	return ECheckBoxState::Undetermined;
}

void FAtomSignalFlowNodeDetailFilterSettings::ToggleEnableAllNodeDetailFilters()
{
	using namespace Atom::Insights;

	const bool bAllFiltersAreEnabled = GetShowAllNodeDetailFiltersCheckboxState() == ECheckBoxState::Checked;

	const int32 NumFilters = static_cast<int32>(ESignalFlowNodeDetailParam::MAX);

	for (int32 FilterID = 0; FilterID < NumFilters; ++FilterID)
	{
		SetParameterVisibility(static_cast<ESignalFlowNodeDetailParam>(FilterID), !bAllFiltersAreEnabled);
	}
}

void FAtomSignalFlowNodeDetailFilterSettings::SetParameterVisibility(const Atom::Insights::ESignalFlowNodeDetailParam Param, const bool bIsVisible)
{
	using namespace Atom::Insights;

	switch (Param)
	{
		case ESignalFlowNodeDetailParam::Amplitude:
			bAmplitude = bIsVisible;
			break;

		case ESignalFlowNodeDetailParam::Volume:
			bVolume = bIsVisible;
			break;

		case ESignalFlowNodeDetailParam::Pitch:
			bPitch = bIsVisible;
			break;

		case ESignalFlowNodeDetailParam::LPFFreq:
			bLPFFreq = bIsVisible;
			break;

		case ESignalFlowNodeDetailParam::HPFFreq:
			bHPFFreq = bIsVisible;
			break;

		case ESignalFlowNodeDetailParam::Priority:
			bPriority = bIsVisible;
			break;

		case ESignalFlowNodeDetailParam::Distance:
			bDistance = bIsVisible;
			break;

		case ESignalFlowNodeDetailParam::Attenuation:
			bDistanceOcclusionAttenuation = bIsVisible;
			break;

		case ESignalFlowNodeDetailParam::RelativeRenderCost:
			bRelativeRenderCost = bIsVisible;
			break;

		case ESignalFlowNodeDetailParam::SendOutputVolume:
			bSendOutputVolume = bIsVisible;
			break;

		case ESignalFlowNodeDetailParam::AudioComponentName:
			bAudioComponentName = bIsVisible;
			break;

		default:
			ensureMsgf(false, TEXT("Unrecognized ESignalFlowNodeDetailParam value"));
			break;
	}
}
