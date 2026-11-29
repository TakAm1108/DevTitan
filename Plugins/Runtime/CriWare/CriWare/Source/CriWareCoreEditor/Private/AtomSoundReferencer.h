
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"

#include "AtomSoundReferencer.generated.h"

// Forward Declarations
class UAtomSoundBank;
class UAtomSoundBase;

UCLASS()
class UAtomSoundReferencer : public UObject
{
	GENERATED_BODY()

public:

	virtual void Serialize(FArchive& Ar) override;

	// This sidecar lives at the top level of the asset package but must not be seen as an asset
	// (asset registry, data validation such as localization checks, etc.).
	virtual bool IsAsset() const override { return false; }

	static void MakeSearchableResourceForSound(UObject* Object, UAtomSoundBase* AtomSound);

private:

	struct FSearchableResource
	{
		TObjectPtr<UAtomSoundBank> SoundBank = nullptr;
		FName SearchableName = NAME_None;
	};

	TArray<FSearchableResource> Resources;
};

namespace Atom
{
	void ReferenceAllSounds(UObject* Object);
} // namespace
