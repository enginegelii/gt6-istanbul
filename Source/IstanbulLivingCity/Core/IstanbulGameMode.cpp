// ISTANBUL - A LIVING CITY. Original project code.

#include "Core/IstanbulGameMode.h"

#include "IstanbulLivingCity.h"
#include "Player/IstanbulCharacter.h"
#include "Player/IstanbulPlayerController.h"
#include "UI/IstanbulHUD.h"

AIstanbulGameMode::AIstanbulGameMode()
{
	PrimaryActorTick.bCanEverTick = false;

	DefaultPawnClass = AIstanbulCharacter::StaticClass();
	PlayerControllerClass = AIstanbulPlayerController::StaticClass();
	HUDClass = AIstanbulHUD::StaticClass();
}

void AIstanbulGameMode::StartPlay()
{
	Super::StartPlay();
	UE_LOG(LogIstanbul, Log, TEXT("Istanbul - A Living City: game mode started."));
}
