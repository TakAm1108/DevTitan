

#include "AtomSoundfieldEncodingSettingsFactory.h"

#include "ClassViewerModule.h"
#include "ClassViewerFilter.h"
#include "Kismet2/SClassPickerDialog.h"
#include "Modules/ModuleManager.h"

#include "CriWareFactoryUtility.h"
#include "Atom/AtomSpatializationSettings.h"

#define LOCTEXT_NAMESPACE "AtomEditorFactories"

/*
 * Atom Soundfield Encoding Settings Factory
 *****************************************************************************/

UAtomSoundObjectSettingsFactory::UAtomSoundObjectSettingsFactory(const FObjectInitializer& ObjectInitializer)
   : Super(ObjectInitializer)
{
   SupportedClass = UAtomSoundObjectSettings::StaticClass();
   bCreateNew = true;
   bEditorImport = false;
   bEditAfterNew = true;
}

UObject* UAtomSoundObjectSettingsFactory::FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn)
{
	return NewObject<UAtomSoundObjectSettings>(InParent, InName, Flags);
}

/*
 * Atom Ambisonics Encoding Settings Factory
 *****************************************************************************/

UAtomAmbisonicsSettingsFactory::UAtomAmbisonicsSettingsFactory(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SupportedClass = UAtomAmbisonicsSettings::StaticClass();
	bCreateNew = true;
	bEditorImport = false;
	bEditAfterNew = true;
}

UObject* UAtomAmbisonicsSettingsFactory::FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn)
{
	return NewObject<UAtomAmbisonicsSettings>(InParent, InName, Flags);
}

#undef LOCTEXT_NAMESPACE
