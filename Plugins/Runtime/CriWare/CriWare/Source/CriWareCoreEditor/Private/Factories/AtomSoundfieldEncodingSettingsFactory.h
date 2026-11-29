
#pragma once

#include "CoreMinimal.h"
#include "Factories/Factory.h"
#include "UObject/ObjectMacros.h"

#include "AtomSoundfieldEncodingSettingsFactory.generated.h"

// For creating our custom Atom soundfield Sound object encoding settings
UCLASS(MinimalAPI, HideCategories = Object)
class UAtomSoundObjectSettingsFactory
	: public UFactory
{
	GENERATED_BODY()

public:

	UAtomSoundObjectSettingsFactory(const FObjectInitializer& ObjectInitializer);

	//~ Begin UFactory Interface
	virtual UObject* FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn) override;
	//~ End UFactory Interface
};

// For creating our custom Atom soundfield ambisonics encoding settings
UCLASS(MinimalAPI, HideCategories = Object)
class UAtomAmbisonicsSettingsFactory
	: public UFactory
{
	GENERATED_BODY()

public:

	UAtomAmbisonicsSettingsFactory(const FObjectInitializer& ObjectInitializer);

	//~ Begin UFactory Interface
	virtual UObject* FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn) override;
	//~ End UFactory Interface
};
