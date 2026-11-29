#pragma once

#include "ComponentVisualizer.h"
#include "ShowFlags.h"
#include "SceneView.h"
#include "SceneManagement.h"

#include "Atom/AtomAttenuation.h"

// Draws a rounded box defined by an origin and three orthogonal axes.
void DrawOrientedWireRoundedBox(FPrimitiveDrawInterface* PDI, const FVector& Base, const FVector& X, const FVector& Y, const FVector& Z, FVector Extent, float Radius, const FLinearColor& Color, uint8 DepthPriority)
{
	if (Radius > 0.0f)
	{
		const float Signs[] = { 1.f, -1.f };
		const FMatrix M(X, Y, Z, Base);
		const FVector Inner = Extent - Radius;

		// edge rectangles
		const FColor LineColor = Color.ToFColor(true);
		for (float Sign : Signs)
		{
			// draw rectangles centered on each edge
			DrawRectangle(PDI, M.TransformPosition(FVector(Sign * Extent.X, 0, 0)), Y, Z, LineColor, Inner.Y * 2, Inner.Z * 2, SDPG_World);
			DrawRectangle(PDI, M.TransformPosition(FVector(0, Sign * Extent.Y, 0)), X, Z, LineColor, Inner.X * 2, Inner.Z * 2, SDPG_World);
			DrawRectangle(PDI, M.TransformPosition(FVector(0, 0, Sign * Extent.Z)), X, Y, LineColor, Inner.X * 2, Inner.Y * 2, SDPG_World);
		}

		// corner arcs
		for (float Sx : Signs)
		{
			for (float Sy : Signs)
			{
				for (float Sz : Signs)
				{
					// Compute corner position
					const FVector CornerLocal = FVector(Sx * Inner.X, Sy * Inner.Y, Sz * Inner.Z);
					const FVector Corner = M.TransformPosition(CornerLocal);
					// Draw three quarter-arcs per corner using the sign-adjusted axes.
					DrawArc(PDI, Corner, (FVector)(Sy * Y), (FVector)(Sz * Z), 0.f, 90.f, Radius, 8, Color, SDPG_World);
					DrawArc(PDI, Corner, (FVector)(Sz * Z), (FVector)(Sx * X), 0.f, 90.f, Radius, 8, Color, SDPG_World);
					DrawArc(PDI, Corner, (FVector)(Sx * X), (FVector)(Sy * Y), 0.f, 90.f, Radius, 8, Color, SDPG_World);
				}
			}
		}
	}
	else
	{
		DrawOrientedWireBox(PDI, Base, X, Y, Z, Extent, Color, SDPG_World);
	}
}

// Draws a wireframe cone with only an arc of the base circle
void DrawWireConeArc(FPrimitiveDrawInterface* PDI, TArray<FVector>& Verts, const FTransform& Transform, double ConeLength, double ConeAngle, double SideAngle, int32 ConeSides, const FLinearColor& Color, uint8 DepthPriority, float Thickness = 0.0f, float DepthBias = 0.0f, bool bScreenSpace = false)
{
	static const float TwoPI = 2.0f * UE_PI;
	static const float ToRads = UE_PI / 180.0f;
	static const float MaxAngle = 179.8f * ToRads + 0.001f;
	const float ClampedConeAngle = FMath::Clamp(ConeAngle * ToRads, 0.001f, MaxAngle);
	const float SinClampedConeAngle = FMath::Sin(ClampedConeAngle);
	const float CosClampedConeAngle = FMath::Cos(ClampedConeAngle);
	const FVector ConeDirection(1, 0, 0);
	const FVector ConeUpVector(0, 1, 0);
	const FVector ConeLeftVector(0, 0, 1);

	Verts.AddUninitialized(ConeSides);

	if (SideAngle < 360.0f)
	{
		const float SideAngleRads = SideAngle * ToRads + 0.001f;

		for (int32 i = 0; i < Verts.Num(); ++i)
		{
			const float Theta = static_cast<float>((SideAngleRads * i) / (Verts.Num() - 1));
			Verts[i] = (ConeDirection * (ConeLength * CosClampedConeAngle)) +
				((SinClampedConeAngle * ConeLength * FMath::Cos(Theta)) * ConeUpVector) +
				((SinClampedConeAngle * ConeLength * FMath::Sin(Theta)) * ConeLeftVector);
		}
	}
	else // full circle
	{
		for (int32 i = 0; i < Verts.Num(); ++i)
		{
			const float Theta = static_cast<float>((TwoPI * i) / Verts.Num());
			Verts[i] = (ConeDirection * (ConeLength * CosClampedConeAngle)) +
				((SinClampedConeAngle * ConeLength * FMath::Cos(Theta)) * ConeUpVector) +
				((SinClampedConeAngle * ConeLength * FMath::Sin(Theta)) * ConeLeftVector);
		}
	}

	// Transform to world space.
	for (int32 i = 0; i < Verts.Num(); ++i)
	{
		Verts[i] = Transform.TransformPosition(Verts[i]);
	}

	// Draw spokes.
	for (int32 i = 0; i < Verts.Num(); ++i)
	{
		PDI->DrawTranslucentLine(Transform.GetLocation(), Verts[i], Color, DepthPriority, Thickness, DepthBias, bScreenSpace);
	}

	// Draw rim.
	for (int32 i = 0; i < Verts.Num() - 1; ++i)
	{
		PDI->DrawTranslucentLine(Verts[i], Verts[i + 1], Color, DepthPriority, Thickness, DepthBias, bScreenSpace);
	}
	
	if (SideAngle >= 360.0f)
	{
		PDI->DrawTranslucentLine(Verts[Verts.Num() - 1], Verts[0], Color, DepthPriority, Thickness, DepthBias, bScreenSpace);
	}
}

// Draws a wireframe sphere-capped rounded cone with rectangular base
void DrawWireSphereCappedRoundedCone(FPrimitiveDrawInterface* PDI, const FTransform& Transform, float Width, float Height, double ConeLength, double ConeAngle, int32 ConeSides, int32 ArcFrequency, int32 CapSegments, const FLinearColor& Color, uint8 DepthPriority)
{
	const FVector UnitYAxis = Transform.GetUnitAxis(EAxis::Y);
	const FVector UnitZAxis = Transform.GetUnitAxis(EAxis::Z);
	DrawRectangle(PDI, Transform.GetLocation(), UnitYAxis, UnitZAxis, Color.ToFColor(true), Width, Height, SDPG_World);

	TArray<FVector> Rects;

	double Angle = 0.0;
	const FVector E[4] = { 
		{ 0.0, Width * 0.5, Height * 0.5 },
		{ 0.0, -Width * 0.5, Height * 0.5 },
		{ 0.0, -Width * 0.5, -Height * 0.5 },
		{ 0.0, Width * 0.5, -Height * 0.5 } 
	};

	for (int i = 0; i < 4; ++i)
	{
		TArray<FVector> Verts;
		FTransform Trans = FTransform(FQuat(FVector::ForwardVector, Angle), E[i]) * Transform;
			
		DrawWireConeArc(PDI, Verts, Trans, ConeLength, ConeAngle, 90.0, ConeSides / 4, Color, DepthPriority);
		Rects.Add(Verts[0]);
		Rects.Add(Verts.Last());

		Angle += UE_HALF_PI;
	}

	for (int i = 1; i < Rects.Num(); i += 2)
	{
		PDI->DrawTranslucentLine(Rects[i], Rects[(i + 1) % Rects.Num()], Color, DepthPriority);
	}
}

// Same as DrawWireSphereCappedCone, but can handle angles until 180 degrees.
void DrawWireSphereCappedCone2(FPrimitiveDrawInterface* PDI, const FTransform& Transform, double ConeLength, double ConeAngle, int32 ConeSides, int32 ArcFrequency, int32 CapSegments, const FLinearColor& Color, uint8 DepthPriority)
{
	// The cap only works if there are an even number of verts generated so add another if needed 
	if ((ConeSides & 0x1) != 0)
	{
		++ConeSides;
	}

	TArray<FVector> Verts;
	DrawWireConeArc(PDI, Verts, Transform, ConeLength, ConeAngle, 360.0f, ConeSides, Color, DepthPriority, 0);

	// Draw arcs
	int32 ArcCount = (int32)(Verts.Num() / 2);
	for (int32 i = 0; i < ArcCount; i += ArcFrequency)
	{
		const FVector X = Transform.GetUnitAxis(EAxis::X);
		FVector Y = Verts[i] - Verts[ArcCount + i]; Y.Normalize();

		DrawArc(PDI, Transform.GetTranslation(), X, Y, -ConeAngle, ConeAngle, ConeLength, CapSegments, Color, DepthPriority);
	}
}

template<class T>
class TAtomAttenuatedComponentVisualizer
	: public FComponentVisualizer
{
public:

	//~ Begin FComponentVisualizer Interface
	virtual void DrawVisualization(const UActorComponent* Component, const FSceneView* View, FPrimitiveDrawInterface* PDI) override
	{
		if (IsVisualizerEnabled(View->Family->EngineShowFlags))
		{
			const T* AttenuatedComponent = Cast<const T>(Component);
			if (AttenuatedComponent != nullptr)
			{
				const FTransform& Transform = AttenuatedComponent->GetComponentTransform();

				TMultiMap<EAtomAttenuationShape, FAtomAttenuationSettings::AttenuationShapeDetails> ShapeDetailsMap;
				AttenuatedComponent->CollectAttenuationShapesForVisualization(ShapeDetailsMap);

				DrawAttenuationVisualization(Transform, ShapeDetailsMap, View, PDI);
			}
		}
	}
	//~ End FComponentVisualizer Interface

protected:

	void DrawAttenuationVisualization(const FTransform& Transform, const TMultiMap<EAtomAttenuationShape, FAtomAttenuationSettings::AttenuationShapeDetails>& ShapeDetailsMap, const FSceneView* View, FPrimitiveDrawInterface* PDI)
	{
		const FVector Translation = Transform.GetTranslation();
		const FVector UnitXAxis = Transform.GetUnitAxis(EAxis::X);
		const FVector UnitYAxis = Transform.GetUnitAxis(EAxis::Y);
		const FVector UnitZAxis = Transform.GetUnitAxis(EAxis::Z);

		for (const TPair<EAtomAttenuationShape, FAtomAttenuationSettings::AttenuationShapeDetails>& ShapeDetailsPair : ShapeDetailsMap)
		{
			const FColor OuterRadiusColor(255, 153, 0);
			const FColor InnerRadiusColor(216, 130, 0);
			const FColor OuterConeRadiusColor(204, 102, 0);
			const FColor InnerConeRadiusColor(153, 77, 0);

			const FAtomAttenuationSettings::AttenuationShapeDetails& ShapeDetails = ShapeDetailsPair.Value;
			switch (ShapeDetailsPair.Key)
			{
			case EAtomAttenuationShape::Box:

				if (ShapeDetails.Falloff > 0.f)
				{
					DrawOrientedWireBox(PDI, Translation, UnitXAxis, UnitYAxis, UnitZAxis, ShapeDetails.Extents + FVector(ShapeDetails.Falloff), OuterRadiusColor, SDPG_World);
					DrawOrientedWireBox(PDI, Translation, UnitXAxis, UnitYAxis, UnitZAxis, ShapeDetails.Extents, InnerRadiusColor, SDPG_World);
				}
				else
				{
					DrawOrientedWireBox(PDI, Translation, UnitXAxis, UnitYAxis, UnitZAxis, ShapeDetails.Extents, OuterRadiusColor, SDPG_World);
				}
				break;

			case EAtomAttenuationShape::AtomCapsule:
			case EAtomAttenuationShape::Capsule:

				if (ShapeDetails.Falloff > 0.f)
				{
					DrawWireCapsule(PDI, Translation, UnitXAxis, UnitYAxis, UnitZAxis, OuterRadiusColor, ShapeDetails.Extents.Y + ShapeDetails.Falloff, ShapeDetails.Extents.X + ShapeDetails.Falloff, 25, SDPG_World);
					DrawWireCapsule(PDI, Translation, UnitXAxis, UnitYAxis, UnitZAxis, InnerRadiusColor, ShapeDetails.Extents.Y, ShapeDetails.Extents.X, 25, SDPG_World);
				}
				else
				{
					DrawWireCapsule(PDI, Translation, UnitXAxis, UnitYAxis, UnitZAxis, OuterRadiusColor, ShapeDetails.Extents.Y, ShapeDetails.Extents.X, 25, SDPG_World);
				}
				break;

			case EAtomAttenuationShape::Cone:
			{
				FTransform Origin = Transform;
				Origin.SetScale3D(FVector(1.f));
				Origin.SetTranslation(Translation - (UnitXAxis * ShapeDetails.ConeOffset));

				if (ShapeDetails.Falloff > 0.f || ShapeDetails.Extents.Z > 0.f)
				{
					float ConeRadius = ShapeDetails.Extents.X + ShapeDetails.Falloff + ShapeDetails.ConeOffset;
					float ConeAngle = ShapeDetails.Extents.Y + ShapeDetails.Extents.Z;
					DrawWireSphereCappedCone(PDI, Origin, ConeRadius, ConeAngle, 16, 4, 10, OuterRadiusColor, SDPG_World);

					ConeRadius = ShapeDetails.Extents.X + ShapeDetails.ConeOffset;
					ConeAngle = ShapeDetails.Extents.Y;
					DrawWireSphereCappedCone(PDI, Origin, ConeRadius, ConeAngle, 16, 4, 10, InnerRadiusColor, SDPG_World);
				}
				else
				{
					const float ConeRadius = ShapeDetails.Extents.X + ShapeDetails.ConeOffset;
					const float ConeAngle = ShapeDetails.Extents.Y;
					DrawWireSphereCappedCone(PDI, Origin, ConeRadius, ConeAngle, 16, 4, 10, OuterRadiusColor, SDPG_World);
				}

				if (!FMath::IsNearlyZero(ShapeDetails.ConeSphereRadius, KINDA_SMALL_NUMBER))
				{
					if (ShapeDetails.ConeSphereFalloff > 0.f)
					{
						DrawWireSphereAutoSides(PDI, Origin, OuterRadiusColor, ShapeDetails.ConeSphereRadius + ShapeDetails.ConeSphereFalloff, SDPG_World);
						DrawWireSphereAutoSides(PDI, Origin, InnerRadiusColor, ShapeDetails.ConeSphereRadius, SDPG_World);
					}
					else
					{
						DrawWireSphereAutoSides(PDI, Origin, OuterRadiusColor, ShapeDetails.ConeSphereRadius, SDPG_World);
					}
				}
				break;
			}

			case EAtomAttenuationShape::AtomCone:
			{
				FTransform Origin = Transform;
				Origin.SetScale3D(FVector(1.f));
				Origin.SetTranslation(Translation);

				if (ShapeDetails.Falloff > 0.f || ShapeDetails.Extents.Z > 0.f)
				{
					float ConeRadius = ShapeDetails.Extents.X + ShapeDetails.Falloff;
					float ConeAngle = ShapeDetails.Extents.Y + ShapeDetails.Extents.Z;
					DrawWireSphereCappedCone2(PDI, Origin, ConeRadius, ConeAngle, 16, 4, 10, OuterRadiusColor, SDPG_World);

					ConeRadius = ShapeDetails.Extents.X;
					ConeAngle = ShapeDetails.Extents.Y;
					DrawWireSphereCappedCone2(PDI, Origin, ConeRadius, ConeAngle, 16, 4, 10, InnerRadiusColor, SDPG_World);
				}
				else
				{
					const float ConeRadius = ShapeDetails.Extents.X;
					const float ConeAngle = ShapeDetails.Extents.Y;
					DrawWireSphereCappedCone2(PDI, Origin, ConeRadius, ConeAngle, 16, 4, 10, OuterRadiusColor, SDPG_World);
				}

				if (!FMath::IsNearlyZero(ShapeDetails.ConeSphereRadius, KINDA_SMALL_NUMBER))
				{
					if (ShapeDetails.ConeSphereFalloff > 0.f)
					{
						DrawWireSphereAutoSides(PDI, Origin, OuterRadiusColor, ShapeDetails.ConeSphereRadius + ShapeDetails.ConeSphereFalloff, SDPG_World);
						DrawWireSphereAutoSides(PDI, Origin, InnerRadiusColor, ShapeDetails.ConeSphereRadius, SDPG_World);
					}
					else
					{
						DrawWireSphereAutoSides(PDI, Origin, OuterRadiusColor, ShapeDetails.ConeSphereRadius, SDPG_World);
					}
				}
				break;
			}

			case EAtomAttenuationShape::AtomSphere:
			case EAtomAttenuationShape::Sphere:

				if (ShapeDetails.Falloff > 0.f)
				{
					DrawWireSphereAutoSides(PDI, Translation, OuterRadiusColor, ShapeDetails.Extents.X + ShapeDetails.Falloff, SDPG_World);
					DrawWireSphereAutoSides(PDI, Translation, InnerRadiusColor, ShapeDetails.Extents.X, SDPG_World);
				}
				else
				{
					DrawWireSphereAutoSides(PDI, Translation, OuterRadiusColor, ShapeDetails.Extents.X, SDPG_World);
				}
				break;

			case EAtomAttenuationShape::AtomCuboid:
			{
				const float BoxRadius = ShapeDetails.ConeOffset; // Box Radius from ConeOffset
				FVector BoxExtents = ShapeDetails.Extents + BoxRadius;

				// cube part
				if (ShapeDetails.Falloff > 0.f)
				{
					DrawOrientedWireRoundedBox(PDI, Translation, UnitXAxis, UnitYAxis, UnitZAxis, BoxExtents + ShapeDetails.Falloff, BoxRadius + ShapeDetails.Falloff, OuterRadiusColor, SDPG_World);
					DrawOrientedWireRoundedBox(PDI, Translation, UnitXAxis, UnitYAxis, UnitZAxis, BoxExtents, BoxRadius, InnerRadiusColor, SDPG_World);
				}
				else
				{
					DrawOrientedWireRoundedBox(PDI, Translation, UnitXAxis, UnitYAxis, UnitZAxis, BoxExtents, BoxRadius, InnerRadiusColor, SDPG_World);
				}

				// cone part
				const float Width = ShapeDetails.Extents.Y * 2;
				const float Height = ShapeDetails.Extents.Z * 2;
				const float InnerAngle = ShapeDetails.ConeSphereRadius; // Inner angle from ConeSphereRadius
				FColor InnerConeColor = OuterConeRadiusColor;

				if (ShapeDetails.Falloff > 0.f || ShapeDetails.ConeSphereFalloff > 0.f)
				{					
					const float ConeRadius = BoxRadius + ShapeDetails.Falloff;
					const float OuterAngle = ShapeDetails.ConeSphereFalloff; // Outer angle from ConeSphereFalloff
					const float ConeAngle = InnerAngle + OuterAngle;

					const float Side = ConeAngle < 90.0f ? 1.0f : -1.0f;
					FTransform Origin = Transform;
					Origin.SetScale3D(FVector(1.f));
					Origin.SetTranslation(Translation + (UnitXAxis * ShapeDetails.Extents.X * Side));

					DrawWireSphereCappedRoundedCone(PDI, Origin, Width, Height, ConeRadius, ConeAngle, 16, 4, 10, OuterConeRadiusColor, SDPG_World);

					InnerConeColor = InnerConeRadiusColor;
				}

				const float Side = InnerAngle < 90.0f ? 1.0f : -1.0f;
				FTransform Origin = Transform;
				Origin.SetScale3D(FVector(1.f));
				Origin.SetTranslation(Translation + (UnitXAxis * ShapeDetails.Extents.X * Side));

				DrawWireSphereCappedRoundedCone(PDI, Origin, Width, Height, BoxRadius, InnerAngle, 16, 4, 10, InnerConeColor, SDPG_World);

				break;
			}

			default:
				check(false);
			}
		}
	}

private:

	virtual bool IsVisualizerEnabled(const FEngineShowFlags& ShowFlags) const = 0;
};
