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

	/** A spot near the player start with room to ride off: ground point, heading and the free distance ahead (cm). */
	static bool FindMotorcycleSpot(UWorld* World, const AActor* Ignore, FVector& OutGround, float& OutYaw, float& OutClear);

protected:
	/** The player's motorcycle waits next to the start. Older builds of the map do not contain it, so it is added at run time when missing. */
	void EnsurePlayerMotorcycle();
};
