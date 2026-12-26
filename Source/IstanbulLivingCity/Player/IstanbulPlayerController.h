// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "IstanbulPlayerController.generated.h"

/**
 * Player controller. Input mapping contexts are owned by the possessed pawn
 * (on foot, car, boat), so the controller stays thin.
 */
UCLASS()
class ISTANBULLIVINGCITY_API AIstanbulPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AIstanbulPlayerController();

	virtual void PlayerTick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;
};
