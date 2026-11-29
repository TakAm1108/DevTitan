
#pragma once

#include "Atom/AtomSpatializationSettings.h"
#include "Extensions/IAtomSoundfieldFormat.h"

class FAtomSoundObjectSettingsProxy : public IAtomSoundfieldEncodingSettingsProxy
{
public:
	EAtomSoundObjectLimit MaxSpatialObjects;

	virtual uint32 GetUniqueId() const override
	{
		return static_cast<uint32>(MaxSpatialObjects);
	}

	virtual TUniquePtr<IAtomSoundfieldEncodingSettingsProxy> Duplicate() const override
	{
		FAtomSoundObjectSettingsProxy* Proxy = new FAtomSoundObjectSettingsProxy();
		Proxy->MaxSpatialObjects = MaxSpatialObjects;
		return TUniquePtr<IAtomSoundfieldEncodingSettingsProxy>(Proxy);
	}
};

class FAtomAmbisonicsSettingsProxy : public IAtomSoundfieldEncodingSettingsProxy
{
public:
	int32 AmbisonicsOrder;

	virtual uint32 GetUniqueId() const override
	{
		return static_cast<uint32>(AmbisonicsOrder);
	}

	virtual TUniquePtr<IAtomSoundfieldEncodingSettingsProxy> Duplicate() const override
	{
		FAtomAmbisonicsSettingsProxy* Proxy = new FAtomAmbisonicsSettingsProxy();
		Proxy->AmbisonicsOrder = AmbisonicsOrder;
		return TUniquePtr<IAtomSoundfieldEncodingSettingsProxy>(Proxy);
	}
};
