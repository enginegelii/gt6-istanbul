// ISTANBUL - A LIVING CITY. Original project code.

#include "Marine/BuoyancyPhysicsComponent.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Marine/IstanbulWaterSubsystem.h"

UBuoyancyPhysicsComponent::UBuoyancyPhysicsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UBuoyancyPhysicsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	SubmergedFraction = 0.f;
	if (!Target || !Target->IsSimulatingPhysics() || SamplePoints.Num() == 0)
	{
		return;
	}

	const UIstanbulWaterSubsystem* Water = UIstanbulWaterSubsystem::Get(this);
	if (!Water)
	{
		return;
	}

	const float Mass = Target->GetMass();
	const float Gravity = -GetWorld()->GetGravityZ();
	const float MassShare = Mass / SamplePoints.Num();
	const FTransform& Xf = Target->GetComponentTransform();

	float Immersion = 0.f;
	for (const FVector& LocalPoint : SamplePoints)
	{
		const FVector WorldPoint = Xf.TransformPosition(LocalPoint);
		float SurfaceZ = 0.f;
		if (!Water->GetWaterSurfaceZ(WorldPoint, SurfaceZ))
		{
			continue;
		}
		const float Depth = SurfaceZ - WorldPoint.Z;
		if (Depth <= 0.f)
		{
			continue;
		}
		const float Fraction = FMath::Min(Depth / PointDepthRange, 1.f);
		const FVector PointVelocity = Target->GetPhysicsLinearVelocityAtPoint(WorldPoint);

		const float Lift = MassShare * Gravity * BuoyancyRatio * Fraction;
		const float Damping = -PointVelocity.Z * MassShare * VerticalDamping * Fraction;
		Target->AddForceAtLocation(FVector(0.f, 0.f, Lift + Damping), WorldPoint);
		Immersion += Fraction;
	}
	SubmergedFraction = Immersion / SamplePoints.Num();

	if (SubmergedFraction > 0.f)
	{
		const float Wet = FMath::Min(SubmergedFraction * 2.f, 1.f);
		const FVector LocalVelocity = Xf.InverseTransformVectorNoScale(Target->GetPhysicsLinearVelocity());
		const FVector LocalDrag(
			-(QuadraticDrag.X * LocalVelocity.X * FMath::Abs(LocalVelocity.X) + LinearDrag.X * LocalVelocity.X),
			-(QuadraticDrag.Y * LocalVelocity.Y * FMath::Abs(LocalVelocity.Y) + LinearDrag.Y * LocalVelocity.Y),
			-(QuadraticDrag.Z * LocalVelocity.Z * FMath::Abs(LocalVelocity.Z) + LinearDrag.Z * LocalVelocity.Z));
		Target->AddForce(Xf.TransformVectorNoScale(LocalDrag) * Wet);

		const FVector Angular = Target->GetPhysicsAngularVelocityInRadians();
		Target->AddTorqueInRadians(FVector(0.f, 0.f, -Angular.Z * YawDamping * Wet), NAME_None, /*bAccelChange*/ true);
	}
}
