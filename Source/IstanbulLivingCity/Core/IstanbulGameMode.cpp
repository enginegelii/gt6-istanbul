// ISTANBUL - A LIVING CITY. Original project code.

#include "Core/IstanbulGameMode.h"
#include "IstanbulLivingCity.h"

AIstanbulGameMode::AIstanbulGameMode()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AIstanbulGameMode::StartPlay()
{
	Super::StartPlay();
	UE_LOG(LogIstanbul, Log, TEXT("Istanbul - A Living City: game mode started."));
}
