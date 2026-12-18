// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BuoyancyPhysicsComponent.generated.h"

class UPrimitiveComponent;

/**
 * Custom multi-point buoyancy for a physics-simulated hull.
 * Each sample point (local to the target body) pushes up proportionally to its depth below the
 * water surface, with vertical damping. Water drag is applied in the hull's local axes
 * (low forward drag, high lateral drag = keel effect) scaled by how much of the hull is wet.
 * Produces heave, pitch and roll naturally from the point distribution.
 */
UCLASS(ClassGroup = (Istanbul), meta = (BlueprintSpawnableComponent))
class ISTANBULLIVINGCITY_API UBuoyancyPhysicsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBuoyancyPhysicsComponent();

	void SetTarget(UPrimitiveComponent* InTarget) { Target = InTarget; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** 0..1, average immersion of the sample points (last tick). */
	UFUNCTION(BlueprintPure, Category = "Istanbul|Buoyancy")
	float GetSubmergedFraction() const { return SubmergedFraction; }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Buoyancy")
	bool IsInWater() const { return SubmergedFraction > 0.f; }

	/** Sample points in the target's local space (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Buoyancy")
	TArray<FVector> SamplePoints;

	/** Upward force of a fully immersed point as a multiple of its share of the weight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Buoyancy")
	float BuoyancyRatio = 2.f;

	/** Depth (cm) at which a point reaches full force. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Buoyancy")
	float PointDepthRange = 40.f;

	/** Vertical damping per point (1/s, relative to the point's mass share). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Buoyancy")
	float VerticalDamping = 3.f;

	/** Quadratic drag (kg/cm) along local X (forward), Y (lateral), Z. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Buoyancy")
	FVector QuadraticDrag = FVector(0.12f, 2.0f, 0.5f);

	/** Linear drag (kg/s) along local X, Y, Z. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Buoyancy")
	FVector LinearDrag = FVector(60.f, 400.f, 200.f);

	/** Extra yaw damping in water (1/s), prevents endless spinning. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Buoyancy")
	float YawDamping = 0.8f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UPrimitiveComponent> Target;

	float SubmergedFraction = 0.f;
};
