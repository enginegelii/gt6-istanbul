// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "IstanbulGameMode.generated.h"

/**
 * Root game mode for the open-world sandbox.
 * Phase 0 stub: gameplay classes (pawn, controller, HUD) are wired in Phase 1.
 */
UCLASS()
class ISTANBULLIVINGCITY_API AIstanbulGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AIstanbulGameMode();

	virtual void StartPlay() override;
};
