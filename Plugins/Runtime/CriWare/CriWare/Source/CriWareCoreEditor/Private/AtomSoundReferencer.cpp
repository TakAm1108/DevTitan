

#include "AtomSoundReferencer.h"

#include "Atom/AtomSoundBase.h"
#include "Atom/AtomSoundBank.h"

void UAtomSoundReferencer::Serialize(FArchive& Ar)
{
	Super::Serialize(Ar);

	if (Ar.IsSaving() && !Resources.IsEmpty())
	{
		for (const FSearchableResource& Resource : Resources)
		{
			if (TObjectPtr<UAtomSoundBank> SoundBank = Resource.SoundBank)
			{
				// Register asset reference to the global Reference Viewer maps
				Ar.MarkSearchableName(SoundBank, Resource.SearchableName);
			}
		}
	}
}

void UAtomSoundReferencer::MakeSearchableResourceForSound(UObject* Object, UAtomSoundBase* AtomSound)
{
	if (auto SoundBank = Cast<UAtomSoundBank>(AtomSound->GetSoundResource()))
	{
		// Generate a unique deterministic name for the proxy
		FName AssetTagName = *FString::Printf(TEXT("AtomReferencer_%s"), *Object->GetName());

		// Locate or create the sidecar within the asset package's outer space
		UAtomSoundReferencer* Referencer = FindObject<UAtomSoundReferencer>(Object->GetPackage(), *AssetTagName.ToString());
		if (!Referencer)
		{
			Referencer = NewObject<UAtomSoundReferencer>(Object->GetPackage(), AssetTagName, RF_Public | RF_Standalone);
		}

		Referencer->Resources.Emplace(SoundBank, AtomSound->GetFName());
	}
}

namespace Atom
{
	static void CheckPropertyRecursive(FProperty* Property, void* PropertyContainer, UObject* Object)
	{
		if (!Property || !PropertyContainer)
		{
			return;
		}

		// 1: Standard UObject property (e.g., UAudioComponent*, AActor*, etc.)
		if (FObjectProperty* ObjectProp = CastField<FObjectProperty>(Property))
		{
			if (ObjectProp->PropertyClass && ObjectProp->PropertyClass->IsChildOf(UAtomSoundBase::StaticClass()))
			{
				if (UAtomSoundBase* AtomSound = Cast<UAtomSoundBase>(ObjectProp->GetObjectPropertyValue_InContainer(PropertyContainer)))
				{
					UAtomSoundReferencer::MakeSearchableResourceForSound(Object, AtomSound);
				}
			}
			return;
		}

		// 2. Look inside TSoftObjectPtr
		if (FSoftObjectProperty* SoftObjectProp = CastField<FSoftObjectProperty>(Property))
		{
			if (SoftObjectProp->PropertyClass && SoftObjectProp->PropertyClass->IsChildOf(UAtomSoundBase::StaticClass()))
			{
				FSoftObjectPtr SoftObjectPtr = SoftObjectProp->GetPropertyValue_InContainer(PropertyContainer);
				if (UAtomSoundBase* AtomSound = Cast<UAtomSoundBase>(SoftObjectPtr.Get()))
				{
					UAtomSoundReferencer::MakeSearchableResourceForSound(Object, AtomSound);
				}
			}
			return;
		}

		// 3. Look inside Nested Structs
		if (FStructProperty* StructProp = CastField<FStructProperty>(Property))
		{
			void* StructMemoryAddress = StructProp->ContainerPtrToValuePtr<void>(PropertyContainer);
			for (TFieldIterator<FProperty> It(StructProp->Struct); It; ++It)
			{
				CheckPropertyRecursive(*It, StructMemoryAddress, Object);
			}
			return;
		}

		// 4. Look inside TArrays
		if (FArrayProperty* ArrayProp = CastField<FArrayProperty>(Property))
		{
			void* ArrayMemoryAddress = ArrayProp->ContainerPtrToValuePtr<void>(PropertyContainer);
			FScriptArrayHelper ArrayHelper(ArrayProp, ArrayMemoryAddress);
			FProperty* InnerProp = ArrayProp->Inner;

			for (int32 i = 0; i < ArrayHelper.Num(); ++i)
			{
				void* ElementAddress = ArrayHelper.GetRawPtr(i);
				CheckPropertyRecursive(InnerProp, (uint8*)ElementAddress - InnerProp->GetOffset_ForInternal(), Object);
			}
			return;
		}

		// 5. Look inside TSets
		if (FSetProperty* SetProp = CastField<FSetProperty>(Property))
		{
			void* SetMemoryAddress = SetProp->ContainerPtrToValuePtr<void>(PropertyContainer);
			FScriptSetHelper SetHelper(SetProp, SetMemoryAddress);
			FProperty* ElementProp = SetProp->ElementProp;

			for (int32 i = 0; i < SetHelper.Num(); ++i)
			{
				void* ElementAddress = SetHelper.GetElementPtr(i);
				CheckPropertyRecursive(ElementProp, (uint8*)ElementAddress - ElementProp->GetOffset_ForInternal(), Object);
			}
			return;
		}

		// 6. Look inside TMaps
		if (FMapProperty* MapProp = CastField<FMapProperty>(Property))
		{
			void* MapMemoryAddress = MapProp->ContainerPtrToValuePtr<void>(PropertyContainer);
			FScriptMapHelper MapHelper(MapProp, MapMemoryAddress);
			FProperty* KeyProp = MapProp->KeyProp;
			FProperty* ValueProp = MapProp->ValueProp;

			for (int32 i = 0; i < MapHelper.Num(); ++i)
			{
				if (MapHelper.IsValidIndex(i))
				{
					void* KeyAddress = MapHelper.GetKeyPtr(i);
					void* ValueAddress = MapHelper.GetValuePtr(i);
					CheckPropertyRecursive(KeyProp, (uint8*)KeyAddress - KeyProp->GetOffset_ForInternal(), Object);
					CheckPropertyRecursive(ValueProp, (uint8*)ValueAddress - ValueProp->GetOffset_ForInternal(), Object);
				}
			}
			return;
		}
	}

	void ReferenceAllSounds(UObject* Object)
	{
		// Ignore packages, invalid objects
		if (!Object || Object->IsA<UPackage>())
		{
			return;
		}

		// Ignore standard Unreal Engine internal classes
		FString ClassPath = Object->GetClass()->GetPathName();
		if (ClassPath.StartsWith(TEXT("/Script/Engine")) || ClassPath.StartsWith(TEXT("/Engine/")))
		{
			return;
		}

		// Iterate over all properties of the saving object using reflection
		for (TFieldIterator<FProperty> It(Object->GetClass()); It; ++It)
		{
			CheckPropertyRecursive(*It, Object, Object);
		}
	}
} // namespace
