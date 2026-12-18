// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PhysicsVolume.h"
#include "IstanbulWaterVolume.generated.h"

class UBoxComponent;

/**
 * Box-shaped body of water used for gameplay: swimming (as a water physics volume for the
 * character movement component) and surface height queries for buoyancy.
 * Size = actor scale x 100 cm (the box has a 50 cm half extent). The top face is the water surface.
 * Rendering is done separately (Water plugin body or a surface mesh).
 */
UCLASS()
class ISTANBULLIVINGCITY_API AIstanbulWaterVolume : public APhysicsVolume
{
	GENERATED_BODY()

public:
	AIstanbulWaterVolume(const FObjectInitializer& ObjectInitializer);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool IsOverlapInVolume(const USceneComponent& TestComponent) const override;

	/** World Z of the water surface (flat; waves are not simulated yet). */
	UFUNCTION(BlueprintPure, Category = "Istanbul|Water")
	float GetSurfaceZ() const;

	/** True if the XY position lies inside the water footprint. */
	UFUNCTION(BlueprintPure, Category = "Istanbul|Water")
	bool ContainsXY(const FVector& WorldLocation) const;

	/** A pawn counts as swimming when its collision centre is this far below the surface (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Water")
	float SwimCenterDepth = 10.f;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Water")
	TObjectPtr<UBoxComponent> WaterBox;
};
