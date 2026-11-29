
#pragma once

#include "UObject/Object.h"
#include "Templates/SharedPointer.h"

#include "AtomGameplayFlags.h"

#include "AtomGameplayVolumeProxy.generated.h"

#define CRI_API CRIWARECORE_API

// Forward Declarations 
struct FBodyInstance;
struct FAtomProxyMutatorPriorities;
struct FAtomProxyMutatorSearchResult;
class FAtomProxyVolumeMutator;
class UPrimitiveComponent;
class UAtomGameplayVolumeComponent;

/**
 *  UAtomGameplayVolumeProxy - Abstract proxy used on audio thread to represent Atom gameplay volumes.
 */
UCLASS(MinimalAPI, Abstract, EditInlineNew, HideDropdown)
class UAtomGameplayVolumeProxy
	: public UObject
{
	GENERATED_BODY()

public:

	using PayloadFlags = AtomGameplay::EComponentPayload;
	using ProxyMutatorList = TArray<TSharedPtr<FAtomProxyVolumeMutator>>;

	CRI_API UAtomGameplayVolumeProxy(const FObjectInitializer& ObjectInitializer);
	virtual ~UAtomGameplayVolumeProxy() = default;

	CRI_API virtual bool ContainsPosition(const FVector& Position) const;
	CRI_API virtual void InitFromComponent(const UAtomGameplayVolumeComponent* Component);

	CRI_API void FindMutatorPriority(FAtomProxyMutatorPriorities& Priorities) const;
	CRI_API void GatherMutators(const FAtomProxyMutatorPriorities& Priorities, FAtomProxyMutatorSearchResult& OutResult) const;

	CRI_API void AddPayloadType(PayloadFlags InType);
	CRI_API bool HasPayloadType(PayloadFlags InType) const;

	CRI_API uint32 GetVolumeID() const;
	CRI_API uint32 GetWorldID() const;

protected:

	ProxyMutatorList ProxyVolumeMutators;

	uint32 VolumeID = INDEX_NONE;
	uint32 WorldID = INDEX_NONE;
	PayloadFlags PayloadType = PayloadFlags::AGCP_None;
};

/**
 *  UAtomGameplayVolumePrimitiveComponentProxy - Proxy based on a volume's primitive component
 */
UCLASS(MinimalAPI, meta = (DisplayName = "Atom GameplayVolume Primitive Proxy"))
class UAtomGameplayVolumePrimitiveComponentProxy
	: public UAtomGameplayVolumeProxy
{
	GENERATED_BODY()

public:

	CRI_API UAtomGameplayVolumePrimitiveComponentProxy(const FObjectInitializer& ObjectInitializer);
	virtual ~UAtomGameplayVolumePrimitiveComponentProxy() = default;

	CRI_API virtual bool ContainsPosition(const FVector& Position) const override;
	CRI_API virtual void InitFromComponent(const UAtomGameplayVolumeComponent* Component) override;

	TWeakObjectPtr<UPrimitiveComponent> GetPrimitiveComponent() const { return WeakPrimitive; }

protected:
	
	TWeakObjectPtr<UPrimitiveComponent> WeakPrimitive;
};

/**
 *  UAtomGameplayVolumeConditionProxy - Proxy for use with the UAtomGameplayCondition interface
 */
UCLASS(MinimalAPI, meta = (DisplayName = "Atom GameplayVolume Condition Proxy"))
class UAtomGameplayVolumeConditionProxy
	: public UAtomGameplayVolumeProxy
{
	GENERATED_BODY()

public:

	CRI_API UAtomGameplayVolumeConditionProxy(const FObjectInitializer& ObjectInitializer);
	virtual ~UAtomGameplayVolumeConditionProxy() = default;

	CRI_API virtual bool ContainsPosition(const FVector& Position) const override;
	CRI_API virtual void InitFromComponent(const UAtomGameplayVolumeComponent* Component) override;

protected:

	TWeakObjectPtr<const UObject> WeakObject;
};

#undef CRI_API
