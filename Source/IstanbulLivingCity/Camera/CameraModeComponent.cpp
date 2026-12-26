// ISTANBUL - A LIVING CITY. Original project code.

#include "Camera/CameraModeComponent.h"

#include "Camera/CameraComponent.h"
#include "Characters/IstanbulBodyComponent.h"
#include "Player/IstanbulCharacter.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"

UCameraModeComponent::UCameraModeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UCameraModeComponent::Initialize(USpringArmComponent* InBoom, UCameraComponent* InThirdPerson, UCameraComponent* InFirstPerson)
{
	Boom = InBoom;
	ThirdPersonCamera = InThirdPerson;
	FirstPersonCamera = InFirstPerson;
	ApplyMode();
}

void UCameraModeComponent::SetMode(EIstanbulCameraMode NewMode)
{
	if (Mode == NewMode)
	{
		return;
	}
	Mode = NewMode;
	ApplyMode();
	OnCameraModeChanged.Broadcast(Mode);
}

void UCameraModeComponent::ToggleMode()
{
	SetMode(Mode == EIstanbulCameraMode::ThirdPerson ? EIstanbulCameraMode::FirstPerson : EIstanbulCameraMode::ThirdPerson);
}

void UCameraModeComponent::ApplyMode()
{
	if (!ThirdPersonCamera || !FirstPersonCamera)
	{
		return;
	}

	const bool bFirstPerson = (Mode == EIstanbulCameraMode::FirstPerson);

	ThirdPersonCamera->SetActive(!bFirstPerson);
	FirstPersonCamera->SetActive(bFirstPerson);

	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		// First person: body follows the view. Third person: body faces movement.
		Character->bUseControllerRotationYaw = bFirstPerson;
		if (UCharacterMovementComponent* Move = Character->GetCharacterMovement())
		{
			Move->bOrientRotationToMovement = !bFirstPerson;
		}

		// Until a dedicated first-person body rig exists, hide the full-body mesh from the
		// owning player's view in first person (it still casts shadows and is visible to others).
		if (USkeletalMeshComponent* Mesh = Character->GetMesh())
		{
			Mesh->SetOwnerNoSee(bFirstPerson);
			Mesh->bCastHiddenShadow = bFirstPerson;
		}
		if (const AIstanbulCharacter* IstanbulCharacter = Cast<AIstanbulCharacter>(Character))
		{
			if (IstanbulCharacter->GetBody())
			{
				IstanbulCharacter->GetBody()->SetOwnerNoSee(bFirstPerson);
			}
		}
	}
}
