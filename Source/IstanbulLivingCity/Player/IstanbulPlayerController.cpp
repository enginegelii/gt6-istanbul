// ISTANBUL - A LIVING CITY. Original project code.

#include "Player/IstanbulPlayerController.h"

AIstanbulPlayerController::AIstanbulPlayerController()
{
	bShowMouseCursor = false;
}

void AIstanbulPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalController())
	{
		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);
	}
}
