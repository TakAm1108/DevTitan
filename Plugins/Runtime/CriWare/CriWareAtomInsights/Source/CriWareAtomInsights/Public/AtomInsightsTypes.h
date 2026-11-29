
#pragma once

#include "Math/UnrealMathUtility.h"

// Standalone copies of a few trivial CriWareCore symbols (CriWareDefines.h, Atom/AtomUtility.h),
// kept here so the base CriWareAtomInsights module can build against the "UnrealInsights" Program
// target, which cannot compile against CriWareCore (full Engine dependency, not Program-eligible).
using FAtomRuntimeId = uint32;

#define ATOM_MIN_VOLUME_DECIBELS -96.0f
#define ATOM_MAX_VOLUME 4.0f
#define ATOM_MIN_FILTER_FREQUENCY 24.0f
#define ATOM_MAX_FILTER_FREQUENCY 24000.0f

#if !WITH_ENGINE
namespace Atom
{
	// Function to convert linear scale volume to decibels.
	static FORCEINLINE float ConvertToDecibels(const float InLinear, const float InFloor = UE_SMALL_NUMBER)
	{
		return 20.0f * FMath::LogX(10.0f, FMath::Max(InLinear, InFloor));
	}
}
#endif // !WITH_ENGINE
