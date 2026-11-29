
#include "Atom/AtomSpatializationSettings.h"

#include "Atom/AtomSpatializationSettingsProxies.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AtomSpatializationSettings)

int32 UAtomSoundObjectSettings::GetMaxObjectCount() const
{
	return 1 << (static_cast<uint8>(MaxSpatialObjects) + 4);
}

TUniquePtr<IAtomSoundfieldEncodingSettingsProxy> UAtomSoundObjectSettings::GetProxy() const
{
	FAtomSoundObjectSettingsProxy* Settings = new FAtomSoundObjectSettingsProxy();
	Settings->MaxSpatialObjects = MaxSpatialObjects;

	return TUniquePtr<IAtomSoundfieldEncodingSettingsProxy>(Settings);
}

int32 UAtomAmbisonicsSettings::GetAmbisonicsNumChannels() const
{
	return FMath::Square(AmbisonicsOrder + 1);
}

TUniquePtr<IAtomSoundfieldEncodingSettingsProxy> UAtomAmbisonicsSettings::GetProxy() const
{
	FAtomAmbisonicsSettingsProxy* Settings = new FAtomAmbisonicsSettingsProxy();
	Settings->AmbisonicsOrder = AmbisonicsOrder;

	return TUniquePtr<IAtomSoundfieldEncodingSettingsProxy>(Settings);
}