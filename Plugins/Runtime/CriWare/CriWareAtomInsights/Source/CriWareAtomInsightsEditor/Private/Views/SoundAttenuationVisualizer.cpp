
#include "SoundAttenuationVisualizer.h"

#include "DrawDebugHelpers.h"
#include "Engine/World.h"

#include "Atom/AtomSoundBase.h"
#include "Atom/AtomDebug.h"

namespace Atom::Insights
{
	FSoundAttenuationVisualizer::FSoundAttenuationVisualizer(const FColor& InColor)
		: Color(InColor)
	{
		
	}
	
	void FSoundAttenuationVisualizer::Draw(float InDeltaTime, const FTransform& InTransform, const UObject& InObject, const UWorld& InWorld) const
	{
		if (LastObjectId != InObject.GetUniqueID())
		{
			ShapeDetailsMap.Reset();
			
			if (const UAtomSoundBase* SoundBase = Cast<UAtomSoundBase>(&InObject))
			{
				if (const FAtomAttenuationSettings* Settings = SoundBase->GetAttenuationSettingsToApply())
				{
					Settings->CollectAttenuationShapesForVisualization(ShapeDetailsMap);
				}
			}
			else
			{
				return;
			}
		}
		
		LastObjectId = InObject.GetUniqueID();

		for (const auto& [AttenuationShape, ShapeDetails] : ShapeDetailsMap)
		{
			switch (AttenuationShape)
			{
				case EAtomAttenuationShape::AtomSphere:
				case EAtomAttenuationShape::Sphere:
				{
					if (ShapeDetails.Falloff > 0.f)
					{
						DrawDebugSphere(&InWorld, InTransform.GetTranslation(), ShapeDetails.Extents.X + ShapeDetails.Falloff, 10, Color);
						DrawDebugSphere(&InWorld, InTransform.GetTranslation(), ShapeDetails.Extents.X, 10, Color);
					}
					else
					{
						DrawDebugSphere(&InWorld, InTransform.GetTranslation(), ShapeDetails.Extents.X, 10, Color);
					}
					break;
				}

				case EAtomAttenuationShape::Box:
				{
					if (ShapeDetails.Falloff > 0.f)
					{
						DrawDebugBox(&InWorld, InTransform.GetTranslation(), ShapeDetails.Extents + FVector(ShapeDetails.Falloff), InTransform.GetRotation(), Color);
						DrawDebugBox(&InWorld, InTransform.GetTranslation(), ShapeDetails.Extents, InTransform.GetRotation(), Color);
					}
					else
					{
						DrawDebugBox(&InWorld, InTransform.GetTranslation(), ShapeDetails.Extents, InTransform.GetRotation(), Color);
					}
					break;
				}

				case EAtomAttenuationShape::AtomCapsule:
				case EAtomAttenuationShape::Capsule:
				{
					if (ShapeDetails.Falloff > 0.f)
					{
						DrawDebugCapsule(&InWorld, InTransform.GetTranslation(), ShapeDetails.Extents.X + ShapeDetails.Falloff, ShapeDetails.Extents.Y + ShapeDetails.Falloff, InTransform.GetRotation(), Color);
						DrawDebugCapsule(&InWorld, InTransform.GetTranslation(), ShapeDetails.Extents.X, ShapeDetails.Extents.Y, InTransform.GetRotation(), Color);
					}
					else
					{
						DrawDebugCapsule(&InWorld, InTransform.GetTranslation(), ShapeDetails.Extents.X, ShapeDetails.Extents.Y, InTransform.GetRotation(), Color);
					}
					break;
				}

				case EAtomAttenuationShape::AtomCone:
				case EAtomAttenuationShape::Cone:
				{
					const FVector Origin = InTransform.GetTranslation() - (InTransform.GetUnitAxis(EAxis::X));
					const float ConeOffset = AttenuationShape == EAtomAttenuationShape::Cone ? ShapeDetails.ConeOffset : 0.f;

					if (ShapeDetails.Falloff > 0.f || ShapeDetails.Extents.Z > 0.f)
					{
						const float OuterAngle = FMath::DegreesToRadians(ShapeDetails.Extents.Y + ShapeDetails.Extents.Z);
						const float InnerAngle = FMath::DegreesToRadians(ShapeDetails.Extents.Y);
						DrawDebugCone(&InWorld, Origin, InTransform.GetUnitAxis(EAxis::X), ShapeDetails.Extents.X + ShapeDetails.Falloff + ConeOffset, OuterAngle, OuterAngle, 10, Color);
						DrawDebugCone(&InWorld, Origin, InTransform.GetUnitAxis(EAxis::X), ShapeDetails.Extents.X + ConeOffset, InnerAngle, InnerAngle, 10, Color);
					}
					else
					{
						const float Angle = FMath::DegreesToRadians(ShapeDetails.Extents.Y);
						DrawDebugCone(&InWorld, Origin, InTransform.GetUnitAxis(EAxis::X), ShapeDetails.Extents.X + ConeOffset, Angle, Angle, 10, Color);
					}

					if (!FMath::IsNearlyZero(ShapeDetails.ConeSphereRadius, UE_KINDA_SMALL_NUMBER))
					{
						if (ShapeDetails.ConeSphereFalloff > 0.f)
						{

							DrawDebugSphere(&InWorld, Origin, ShapeDetails.ConeSphereRadius + ShapeDetails.ConeSphereFalloff, 10, Color);
							DrawDebugSphere(&InWorld, Origin, ShapeDetails.ConeSphereRadius, 10, Color);
						}
						else
						{
							DrawDebugSphere(&InWorld, Origin, ShapeDetails.ConeSphereRadius, 10, Color);
						}
					}

					break;
				}

				case EAtomAttenuationShape::AtomCuboid:
				{
					const float BoxRadius = ShapeDetails.ConeOffset; // Box Radius from ConeOffset
					FVector BoxExtents = ShapeDetails.Extents + BoxRadius;

					// cube part
					if (ShapeDetails.Falloff > 0.f)
					{
						DrawDebugRoundedBox(&InWorld, InTransform.GetTranslation(), BoxExtents + FVector(ShapeDetails.Falloff), InTransform.GetRotation(), BoxRadius + ShapeDetails.Falloff, 4, FColor(155, 155, 255));
						DrawDebugRoundedBox(&InWorld, InTransform.GetTranslation(), BoxExtents, InTransform.GetRotation(), BoxRadius, 4, FColor(55, 55, 255));
					}
					else
					{
						DrawDebugRoundedBox(&InWorld, InTransform.GetTranslation(), BoxExtents, InTransform.GetRotation(), BoxRadius, 4, FColor(155, 155, 255));
					}

					// cone part
					const float Width = ShapeDetails.Extents.Y * 2;
					const float Height = ShapeDetails.Extents.Z * 2;
					const float InnerAngle = FMath::DegreesToRadians(ShapeDetails.ConeSphereRadius); // Inner angle from ConeSphereRadius
					FColor InnerConeColor = FColor(155, 155, 255);

					if (ShapeDetails.Falloff > 0.f || ShapeDetails.ConeSphereFalloff > 0.f)
					{
						const float ConeRadius = BoxRadius + ShapeDetails.Falloff;
						const float OuterAngle = FMath::DegreesToRadians(ShapeDetails.ConeSphereFalloff); // Outer angle from ConeSphereFalloff
						const float ConeAngle = InnerAngle + OuterAngle;

						const float Side = ConeAngle < UE_HALF_PI ? 1.0f : -1.0f;
						FVector Origin = InTransform.GetTranslation() + (InTransform.GetUnitAxis(EAxis::X) * ShapeDetails.Extents.X * Side);

						DrawDebugBoxRoundedCone(&InWorld, Origin, InTransform.GetRotation(), Width, Height, ConeRadius, ConeAngle, 12, FColor(155, 155, 255));

						InnerConeColor = FColor(55, 55, 255);
					}

					const float Side = InnerAngle < UE_HALF_PI ? 1.0f : -1.0f;
					FVector Origin = InTransform.GetTranslation() + (InTransform.GetUnitAxis(EAxis::X) * ShapeDetails.Extents.X * Side);

					DrawDebugBoxRoundedCone(&InWorld, Origin, InTransform.GetRotation(), Width, Height, BoxRadius, InnerAngle, 12, InnerConeColor);

					break;
				}

				default:
				{
					break;
				}
			}
		}
	}
} // namespace
