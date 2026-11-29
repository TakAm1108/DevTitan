
#include "Settings/AtomEventLogSettings.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AtomEventLogSettings)

#if WITH_EDITOR

FAtomEventLogSettings::FOnReadEventLogSettings FAtomEventLogSettings::OnReadSettings;
FAtomEventLogSettings::FOnWriteEventLogSettings FAtomEventLogSettings::OnWriteSettings;
FAtomEventLogSettings::FOnRequestReadEventLogSettings FAtomEventLogSettings::OnRequestReadSettings;
FAtomEventLogSettings::FOnRequestWriteEventLogSettings FAtomEventLogSettings::OnRequestWriteSettings;

#endif // WITH_EDITOR
