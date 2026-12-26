// ISTANBUL - A LIVING CITY. Original project code.

#include "Player/IstanbulPlayerController.h"

#include "Audio/IstanbulAudioSubsystem.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"

AIstanbulPlayerController::AIstanbulPlayerController()
{
	bShowMouseCursor = false;
}

void AIstanbulPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	// N: music on / off (works on foot and in every vehicle).
	if (WasInputKeyJustPressed(EKeys::N))
	{
		if (UIstanbulAudioSubsystem* Audio = GetWorld()->GetSubsystem<UIstanbulAudioSubsystem>())
		{
			Audio->ToggleMusic();
		}
	}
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
