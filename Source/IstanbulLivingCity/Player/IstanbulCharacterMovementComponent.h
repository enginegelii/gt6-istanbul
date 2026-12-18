// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IstanbulCharacterMovementComponent.generated.h"

/**
 * Character movement with immersion computed from AIstanbulWaterVolume surface heights,
 * so swimming floats the character with the head above the water.
 */
UCLASS()
class ISTANBULLIVINGCITY_API UIstanbulCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UIstanbulCharacterMovementComponent();

	virtual float ImmersionDepth() const override;

protected:
	virtual void PhysFalling(float DeltaTime, int32 Iterations) override;
};
