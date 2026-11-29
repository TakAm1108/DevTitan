/****************************************************************************
 *
 * CRI Middleware SDK
 *
 * Copyright (c) 2021 CRI Middleware Co., Ltd.
 *
 * Library  : CRIWARE plugin for Unreal Engine
 * Module   : CriWareCore
 * File     : AtomAttenuation.cpp
 *
 ****************************************************************************/

#include "Atom/AtomAttenuation.h"

#include "CriWareCorePrivate.h"
#include "Atom/Atom.h"
#include "Atom/AtomRuntime.h"
#include "Atom/AtomCustomVersion.h"

#define LOCTEXT_NAMESPACE "AtomAttenuation"

namespace
{
	static const float MinAttenuationValue = 1.e-3f;
	static const float MinAttenuationValueDb = -60.0f;
} // namespace <>

/*
 * FAtomAttenuationSettings implementation
 *****************************************************************************/

FAtomAttenuationSettings::FAtomAttenuationSettings()
	: bAttenuate(true)
	, bSpatialize(true)
	, bAttenuateWithLPF(false)
	, bEnableListenerFocus(false)
	, bEnableFocusInterpolation(false)
	, bEnableOcclusion(false)
	, bUseComplexCollisionForOcclusion(false)
	//, bEnableReverbSend(true)
	, bEnablePriorityAttenuation(false)
	, bApplyNormalizationToStereoSounds(false)
	, bEnableLogFrequencyScaling(false)
	, bEnableBusSends(false)
	, bEnableSourceDataOverride(false)
	, DistanceAlgorithm(EAtomAttenuationDistanceModel::Logarithmic)
	, AttenuationShape(EAtomAttenuationShape::Sphere)
	, FalloffMode(EAtomNaturalSoundFalloffMode::Continues)
	, dBAttenuationAtMax(MinAttenuationValueDb)
	, AbsorptionMethod(EAtomAirAbsorptionMethod::Linear)
	, SpatializationAlgorithm(EAtomSpatializationAlgorithm::Default)
	, OcclusionTraceChannel(ECC_Visibility)
	//, ReverbSendMethod(EReverbSendMethod::Linear)
	, PriorityAttenuationMethod(EAtomPriorityAttenuationMethod::Linear)
	, AttenuationShapeExtents(400.0f, 0.0f, 0.0f)
	, ConeOffset(0.f)
	, ConeOutsideLevel(0.0f)
	, FalloffDistance(3600.0f)
	, ConeSphereRadius(0.f)
	, ConeSphereFalloffDistance(0.f)
#if WITH_EDITORONLY_DATA
	, OmniRadius_DEPRECATED(0.0f)
#endif
	, BinauralRadius(0.0f)
	, NonSpatializedRadiusStart(0.0f)
	, NonSpatializedRadiusEnd(0.0f)
	, NonSpatializedRadiusMode(EAtomNonSpatializedRadiusSpeakerMapMode::Direct2D)
	, StereoSpread(200.0f)
	, LPFRadiusMin(3000.f)
	, LPFRadiusMax(6000.f)
	, LPFFrequencyAtMin(ATOM_MAX_FILTER_FREQUENCY)
	, LPFFrequencyAtMax(ATOM_MAX_FILTER_FREQUENCY)
	, HPFFrequencyAtMin(ATOM_MIN_FILTER_FREQUENCY)
	, HPFFrequencyAtMax(ATOM_MIN_FILTER_FREQUENCY)
	, FocusAzimuth(30.0f)
	, NonFocusAzimuth(60.0f)
	, FocusDistanceScale(1.0f)
	, NonFocusDistanceScale(1.0f)
	, FocusPriorityScale(1.0f)
	, NonFocusPriorityScale(1.0f)
	, FocusVolumeAttenuation(1.0f)
	, NonFocusVolumeAttenuation(1.0f)
	, FocusAttackInterpSpeed(1.0f)
	, FocusReleaseInterpSpeed(1.0f)
	, OcclusionLowPassFilterFrequency(ATOM_MAX_FILTER_FREQUENCY)
	, OcclusionVolumeAttenuation(1.0f)
	, OcclusionInterpolationTime(0.1f)
	//, ReverbWetLevelMin(0.3f)
	//, ReverbWetLevelMax(0.95f)
	//, ReverbDistanceMin(UE_REAL_TO_FLOAT(AttenuationShapeExtents.X))
	//, ReverbDistanceMax(UE_REAL_TO_FLOAT(AttenuationShapeExtents.X) + FalloffDistance)
	//, ManualReverbSendLevel(0.0f)
	, PriorityAttenuationMin(1.0f)
	, PriorityAttenuationMax(1.0f)
	, PriorityAttenuationDistanceMin(UE_REAL_TO_FLOAT(AttenuationShapeExtents.X))
	, PriorityAttenuationDistanceMax(UE_REAL_TO_FLOAT(AttenuationShapeExtents.X) + FalloffDistance)
	, ManualPriorityAttenuation(1.0f)
{
#if WITH_EDITOR
	// Localization of unreal properties metadata with LOCTEXT markups and reflection
	CRI_LOCSTRUCT(StaticStruct());
#endif
}

bool FAtomAttenuationSettings::operator==(const FAtomAttenuationSettings& Other) const
{
	return (   bAttenuate				== Other.bAttenuate
			&& bSpatialize				== Other.bSpatialize
			&& NonSpatializedRadiusStart == Other.NonSpatializedRadiusStart
			&& NonSpatializedRadiusEnd   == Other.NonSpatializedRadiusEnd
			&& NonSpatializedRadiusMode  == Other.NonSpatializedRadiusMode
			&& bApplyNormalizationToStereoSounds == Other.bApplyNormalizationToStereoSounds
			&& StereoSpread				== Other.StereoSpread
			&& DistanceAlgorithm		== Other.DistanceAlgorithm
			&& AttenuationShape			== Other.AttenuationShape
			&& dBAttenuationAtMax		== Other.dBAttenuationAtMax
			&& FalloffMode				== Other.FalloffMode
			&& bAttenuateWithLPF		== Other.bAttenuateWithLPF
			&& LPFRadiusMax				== Other.LPFRadiusMax
			&& LPFRadiusMin				== Other.LPFRadiusMin
			&& FalloffDistance			== Other.FalloffDistance
			&& AttenuationShapeExtents	== Other.AttenuationShapeExtents
			&& SpatializationAlgorithm	== Other.SpatializationAlgorithm
			//&& PluginSettings.SpatializationPluginSettingsArray == Other.PluginSettings.SpatializationPluginSettingsArray
			&& LPFFrequencyAtMax		== Other.LPFFrequencyAtMax
			&& LPFFrequencyAtMin		== Other.LPFFrequencyAtMin
			&& HPFFrequencyAtMax		== Other.HPFFrequencyAtMax
			&& HPFFrequencyAtMin		== Other.HPFFrequencyAtMin
			&& bEnableLogFrequencyScaling == Other.bEnableLogFrequencyScaling
			&& bEnableBusSends			== Other.bEnableBusSends
			&& bEnableListenerFocus		== Other.bEnableListenerFocus
			&& FocusAzimuth			== Other.FocusAzimuth
			&& NonFocusAzimuth		== Other.NonFocusAzimuth
			&& FocusDistanceScale		== Other.FocusDistanceScale
			&& FocusPriorityScale		== Other.FocusPriorityScale
			&& NonFocusPriorityScale	== Other.NonFocusPriorityScale
			&& FocusVolumeAttenuation	== Other.FocusVolumeAttenuation
			&& NonFocusVolumeAttenuation == Other.NonFocusVolumeAttenuation
			&& OcclusionTraceChannel	== Other.OcclusionTraceChannel
			&& OcclusionLowPassFilterFrequency == Other.OcclusionLowPassFilterFrequency
			&& OcclusionVolumeAttenuation == Other.OcclusionVolumeAttenuation
			&& OcclusionInterpolationTime == Other.OcclusionInterpolationTime
			//&& PluginSettings.OcclusionPluginSettingsArray == Other.PluginSettings.OcclusionPluginSettingsArray
			//&& bEnableReverbSend		== Other.bEnableReverbSend
			//&& PluginSettings.ReverbPluginSettingsArray == Other.PluginSettings.ReverbPluginSettingsArray
			&& PluginSettings.SourceDataOverridePluginSettingsArray == Other.PluginSettings.SourceDataOverridePluginSettingsArray
			&& PluginSettings.RuntimePluginSettingsArray == Other.PluginSettings.RuntimePluginSettingsArray
			//&& ReverbWetLevelMin		== Other.ReverbWetLevelMin
			//&& ReverbWetLevelMax		== Other.ReverbWetLevelMax
			//&& ReverbDistanceMin		== Other.ReverbDistanceMin
			//&& ReverbDistanceMax		== Other.ReverbDistanceMax
		);
}

void FAtomAttenuationSettings::PostSerialize(const FArchive& Ar)
{
	if (Ar.IsLoading())
	{
		// Check for older version before Atom attenuation shapes were added
		if (Ar.CustomVer(FAtomCustomVersion::GUID) < FAtomCustomVersion::AddAtomAttenuationShapes)
		{
			// Migrate shape to Atom shapes enum
			if (AttenuationShape == EAtomAttenuationShape::Sphere)
			{
				AttenuationShape = EAtomAttenuationShape::AtomSphere;
			}
			else if (AttenuationShape == EAtomAttenuationShape::Cone)
			{
				AttenuationShape = EAtomAttenuationShape::AtomCone;
			}
		}
	}
}

bool FAtomAttenuationSettings::CanUseAtomAttenuation() const
{
	return (AttenuationShape == EAtomAttenuationShape::AtomSphere 
		 || AttenuationShape == EAtomAttenuationShape::AtomCone 
		 || AttenuationShape == EAtomAttenuationShape::AtomCuboid
		 || AttenuationShape == EAtomAttenuationShape::AtomCapsule);
}

float FAtomAttenuationSettings::GetMinDimension() const
{
	float MinDimension = 0.0f;

	switch (AttenuationShape)
	{
	case EAtomAttenuationShape::AtomSphere:
	case EAtomAttenuationShape::AtomCone:
	case EAtomAttenuationShape::Sphere:
	case EAtomAttenuationShape::Cone:

		MinDimension += AttenuationShapeExtents.X;
		break;

	case EAtomAttenuationShape::AtomCuboid:

		MinDimension += ConeOffset; // Inner Radius
		break;

	case EAtomAttenuationShape::AtomCapsule:

		MinDimension += AttenuationShapeExtents.Y;
		break;

	case EAtomAttenuationShape::Box:

		MinDimension += FMath::Max3(AttenuationShapeExtents.X, AttenuationShapeExtents.Y, AttenuationShapeExtents.Z);
		break;

	case EAtomAttenuationShape::Capsule:

		MinDimension += FMath::Max(AttenuationShapeExtents.X, AttenuationShapeExtents.Y);
		break;

	default:
		check(false);
	}

	return FMath::Clamp(MinDimension, 0.0f, static_cast<float>(FAtomRuntime::GetMaxWorldDistance()));
}

float FAtomAttenuationSettings::GetMaxDimension() const
{
	float MaxDimension = GetMinDimension() + GetMaxFalloffDistance();

	return FMath::Clamp(MaxDimension, 0.0f, static_cast<float>(FAtomRuntime::GetMaxWorldDistance()));
}

float FAtomAttenuationSettings::GetMaxFalloffDistance() const
{
	static const float WorldMax = static_cast<float>(FAtomRuntime::GetMaxWorldDistance());
	if (FalloffDistance > WorldMax)
	{
		return WorldMax;
	}

	return FalloffDistance;
}

float FAtomAttenuationSettings::GetConeAnglesAndOutsideLevel(float& InnerAngle, float& OuterAngle) const
{
	switch (AttenuationShape)
	{
	case EAtomAttenuationShape::AtomCone:
	{	
		// Cone - X is Cone Radius, Y is Cone Angle, Z is Cone Falloff Angle
		//const float ConeRadius = AttenuationShapeExtents.X; // inner radius -> inner cone height (min distance)
		const float ConeAngle = AttenuationShapeExtents.Y;
		const float ConeFalloffAngle = AttenuationShapeExtents.Z;
		InnerAngle = ConeAngle;
		OuterAngle = ConeAngle + ConeFalloffAngle;
		break;
	}
	case EAtomAttenuationShape::AtomCuboid:
		// Cuboid - ConeSphereRadius is Inner Angle, ConeSphereFalloffDistance is Outer Angle
		// Extents are used for box dimensions
		InnerAngle = ConeSphereRadius;
		OuterAngle = ConeSphereRadius + ConeSphereFalloffDistance;
		break;
	}

	return ConeOutsideLevel;
}

float FAtomAttenuationSettings::Evaluate(const FTransform& Origin, const FVector Location, const float DistanceScale) const
{
	float AttenuationMultiplier = 1.f;

	switch (AttenuationShape)
	{
	case EAtomAttenuationShape::Sphere:
	{
		const float Distance = FMath::Max<float>(FVector::Dist(Origin.GetTranslation(), Location) - AttenuationShapeExtents.X, 0.f);
		AttenuationMultiplier = AttenuationEval(Distance, FalloffDistance, DistanceScale);
		break;
	}

	case EAtomAttenuationShape::Box:
		AttenuationMultiplier = AttenuationEvalBox(Origin, Location, DistanceScale);
		break;

	case EAtomAttenuationShape::Capsule:
		AttenuationMultiplier = AttenuationEvalCapsule(Origin, Location, DistanceScale);
		break;
	
	case EAtomAttenuationShape::Cone:
		AttenuationMultiplier = AttenuationEvalCone(Origin, Location, DistanceScale);
		break;

	default:
		check(false);
	}

	return AttenuationMultiplier;
}

float FAtomAttenuationSettings::AttenuationEval(const float Distance, const float Falloff, const float DistanceScale) const
{
	// Clamp the input distance between 0.0f and Falloff. If the Distance
	// is actually less than the min value, it will use the min-value of the algorithm/curve
	// rather than assume it's 1.0 (i.e. it could be 0.0 for an inverse curve). Similarly, if the distance
	// is greater than the falloff value, it'll use the algorithm/curve value evaluated at Falloff distance,
	// which could be 1.0 (and not 0.0f).

	const float FalloffCopy = FMath::Max(Falloff, 1.0f);
	float DistanceCopy = Distance * DistanceScale;

	float Result = 0.0f;
	switch (DistanceAlgorithm)
	{
	case EAtomAttenuationDistanceModel::Linear:

		Result = (1.0f - (DistanceCopy / FalloffCopy));
		break;

	case EAtomAttenuationDistanceModel::Logarithmic:
	{
		DistanceCopy = FMath::Max(DistanceCopy, UE_KINDA_SMALL_NUMBER);
		Result = 0.5f * -FMath::Loge(DistanceCopy / FalloffCopy);
	}
	break;

	case EAtomAttenuationDistanceModel::Inverse:
	{
		DistanceCopy = FMath::Max(DistanceCopy, UE_KINDA_SMALL_NUMBER);
		Result = 0.02f / (DistanceCopy / FalloffCopy);
	}
	break;

	case EAtomAttenuationDistanceModel::LogReverse:
	{
		if (DistanceCopy > FalloffCopy)
		{
			Result = 0.0f;
		}
		else
		{
			const float Argument = FMath::Max(1.0f - (DistanceCopy / FalloffCopy), UE_KINDA_SMALL_NUMBER);
			Result = 1.0f + 0.5f * FMath::Loge(Argument);
		}
	}
	break;

	case EAtomAttenuationDistanceModel::NaturalSound:
	{
		check(dBAttenuationAtMax <= 0.0f);
		float Alpha = DistanceCopy / FalloffCopy;
		if (FalloffMode == EAtomNaturalSoundFalloffMode::Hold)
		{
			Alpha = FMath::Clamp(Alpha, 0.0f, 1.0f);
			Result = Audio::ConvertToLinear(Alpha * dBAttenuationAtMax);
		}
		else if (FalloffMode == EAtomNaturalSoundFalloffMode::Silent)
		{
			Alpha = FMath::Clamp(Alpha, 0.0f, 1.0f);
			if (Alpha < 1.0f)
			{
				Result = Audio::ConvertToLinear(Alpha * dBAttenuationAtMax);
			}
			else
			{
				Result = 0.0f;
			}
		}
		else
		{
			Result = Audio::ConvertToLinear(Alpha * dBAttenuationAtMax);
		}
		break;
	}

	case EAtomAttenuationDistanceModel::Custom:

		Result = CustomAttenuationCurve.GetRichCurveConst()->Eval(DistanceCopy / FalloffCopy);
		break;

	default:
		checkf(false, TEXT("Unknown attenuation distance algorithm!"))
			break;
	}

	// Make sure the output is clamped between 0.0 and 1.0f. Some of the algorithms above can
	// result in bad values at the edges.
	return FMath::Clamp(Result, 0.0f, 1.0f);
}

float FAtomAttenuationSettings::AttenuationEvalBox(const FTransform& Origin, const FVector Location, const float DistanceScale) const
{
	const float DistanceSq = ComputeSquaredDistanceFromBoxToPoint(-AttenuationShapeExtents, AttenuationShapeExtents, Origin.InverseTransformPositionNoScale(Location));
	if (FMath::IsNearlyZero(DistanceSq) || DistanceSq < FalloffDistance * FalloffDistance)
	{
		return AttenuationEval(FMath::Sqrt(DistanceSq), FalloffDistance, DistanceScale);
	}

	return 0.f;
}

float FAtomAttenuationSettings::AttenuationEvalCapsule(const FTransform& Origin, const FVector Location, const float DistanceScale) const
{
	float Distance = 0.f;
	const float CapsuleHalfHeight = AttenuationShapeExtents.X;
	const float CapsuleRadius = AttenuationShapeExtents.Y;

	// Capsule devolves to a sphere if HalfHeight <= Radius
	if (CapsuleHalfHeight <= CapsuleRadius)
	{
		Distance = FMath::Max<FVector::FReal>(FVector::Dist(Origin.GetTranslation(), Location) - CapsuleRadius, 0.f);
	}
	else
	{
		const FVector PointOffset = (CapsuleHalfHeight - CapsuleRadius) * Origin.GetUnitAxis(EAxis::Z);
		const FVector StartPoint = Origin.GetTranslation() + PointOffset;
		const FVector EndPoint = Origin.GetTranslation() - PointOffset;

		Distance = FMath::PointDistToSegment(Location, StartPoint, EndPoint) - CapsuleRadius;
	}

	return AttenuationEval(Distance, FalloffDistance, DistanceScale);
}

float FAtomAttenuationSettings::AttenuationEvalCone(const FTransform& Origin, const FVector Location, const float DistanceScale) const
{
	const FVector Forward = Origin.GetUnitAxis(EAxis::X);

	float AttenuationMultiplier = 1.f;
	float SphereAttenuationMultiplier = 0.f;

	const FVector ConeOrigin = Origin.GetTranslation() - (Forward * ConeOffset);

	// Evaluate sphere attenuation If ConeSphereRadius is nonzero
	if (!FMath::IsNearlyZero(ConeSphereRadius))
	{
		const float SphereDistance = FMath::Max<float>(FVector::Dist(ConeOrigin, Location) - ConeSphereRadius, 0.f);
		SphereAttenuationMultiplier = AttenuationEval(SphereDistance, ConeSphereFalloffDistance, DistanceScale);
	}

	// Cone devolves into sphere check if ConeSphereRadius >= AttenuationShapeExtents.X
	if (ConeSphereRadius >= AttenuationShapeExtents.X)
	{
		AttenuationMultiplier = SphereAttenuationMultiplier;
	}
	else
	{
		const float Distance = FMath::Max(FVector::Dist(ConeOrigin, Location) - AttenuationShapeExtents.X, 0.f);
		AttenuationMultiplier *= AttenuationEval(Distance, FalloffDistance, DistanceScale);

		if (AttenuationMultiplier > 0.f)
		{
			const float theta = FMath::RadiansToDegrees(FMath::Abs(FMath::Acos(FVector::DotProduct(Forward, (Location - ConeOrigin).GetSafeNormal()))));
			AttenuationMultiplier *= AttenuationEval(theta - AttenuationShapeExtents.Y, AttenuationShapeExtents.Z, 1.0f);
		}

		AttenuationMultiplier = FMath::Max(AttenuationMultiplier, SphereAttenuationMultiplier);
	}

	return AttenuationMultiplier;
}

void FAtomAttenuationSettings::CollectAttenuationShapesForVisualization(TMultiMap<EAtomAttenuationShape, AttenuationShapeDetails>& ShapeDetailsMap) const
{
	if (bAttenuate)
	{
		AttenuationShapeDetails ShapeDetails = {};
		ShapeDetails.Extents = AttenuationShapeExtents;
		ShapeDetails.Falloff = FalloffDistance;

		if (AttenuationShape == EAtomAttenuationShape::AtomCone)
		{
			ShapeDetails.ConeSphereRadius = GetMinDimension();
			ShapeDetails.ConeSphereFalloff = GetMaxFalloffDistance();
		}
		else if (AttenuationShape == EAtomAttenuationShape::Cone)
		{
			ShapeDetails.ConeOffset = ConeOffset;
			ShapeDetails.ConeSphereRadius = ConeSphereRadius;
			ShapeDetails.ConeSphereFalloff = ConeSphereFalloffDistance;
		}
		else if (AttenuationShape == EAtomAttenuationShape::AtomCuboid)
		{
			ShapeDetails.ConeOffset = ConeOffset; // Inner Radius
			ShapeDetails.ConeSphereRadius = ConeSphereRadius; // Inner Angle
			ShapeDetails.ConeSphereFalloff = ConeSphereFalloffDistance; // Outer Angle
		}

		ShapeDetailsMap.Add(AttenuationShape, MoveTemp(ShapeDetails));
	}
}

float FAtomAttenuationSettings::GetFocusPriorityScale(const struct FAtomGlobalFocusSettings& FocusSettings, float FocusFactor) const
{
	float Focus = FocusSettings.FocusPriorityScale * FocusPriorityScale;
	float NonFocus = FocusSettings.NonFocusPriorityScale * NonFocusPriorityScale;
	float Result = FMath::Lerp(Focus, NonFocus, FocusFactor);
	return FMath::Max(0.0f, Result);
}

float FAtomAttenuationSettings::GetFocusAttenuation(const struct FAtomGlobalFocusSettings& FocusSettings, float FocusFactor) const
{
	float Focus = FocusSettings.FocusVolumeScale * FocusVolumeAttenuation;
	float NonFocus = FocusSettings.NonFocusVolumeScale * NonFocusVolumeAttenuation;
	float Result = FMath::Lerp(Focus, NonFocus, FocusFactor);
	return FMath::Max(0.0f, Result);
}

float FAtomAttenuationSettings::GetFocusDistanceScale(const struct FAtomGlobalFocusSettings& FocusSettings, float FocusFactor) const
{
	float Focus = FocusSettings.FocusDistanceScale * FocusDistanceScale;
	float NonFocus = FocusSettings.NonFocusDistanceScale * NonFocusDistanceScale;
	float Result = FMath::Lerp(Focus, NonFocus, FocusFactor);
	return FMath::Max(0.0f, Result);
}

/* 
 * UAtomAttenuation implementation 
 *****************************************************************************/

UAtomAttenuation::UAtomAttenuation(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	// Localization of unreal properties metadata with LOCTEXT markups and reflection
	CRI_LOCCLASS(GetClass());
#endif
}

#undef LOCTEXT_NAMESPACE
