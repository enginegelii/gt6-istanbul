// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "IstanbulGameMode.generated.h"

/**
 * Root game mode for the open-world sandbox.
 * Uses AIstanbulCharacter, AIstanbulPlayerController and AIstanbulHUD by default.
 */
UCLASS()
class ISTANBULLIVINGCITY_API AIstanbulGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AIstanbulGameMode();

	virtual void StartPlay() override;
};
