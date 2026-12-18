// ISTANBUL - A LIVING CITY. Original project code.

#include "Player/IstanbulCharacter.h"

#include "Camera/CameraComponent.h"
#include "Camera/CameraModeComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Interaction/InteractionComponent.h"
#include "IstanbulLivingCity.h"

namespace IstanbulCharacterPaths
{
	static const TCHAR* Mesh = TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple");
	static const TCHAR* AnimClass = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C");
	static const TCHAR* InputRoot = TEXT("/Game/Input");
}

template <typename T>
static TSoftObjectPtr<T> MakeInputPath(const TCHAR* SubPath, const TCHAR* Name)
{
	return TSoftObjectPtr<T>(FSoftObjectPath(FString::Printf(TEXT("%s%s/%s.%s"), IstanbulCharacterPaths::InputRoot, SubPath, Name, Name)));
}

AIstanbulCharacter::AIstanbulCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(35.f, 90.f);

	// Third-person: body turns toward movement direction, camera is free.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 540.f, 0.f);
	Move->MaxWalkSpeed = RunSpeed;
	Move->MinAnalogWalkSpeed = 20.f;
	Move->MaxAcceleration = 1400.f;
	Move->BrakingDecelerationWalking = 1500.f;
	Move->GroundFriction = 8.f;
	Move->JumpZVelocity = 360.f; // ~66 cm apex
	Move->AirControl = 0.3f;
	Move->BrakingDecelerationFalling = 1500.f;
	Move->SetWalkableFloorAngle(46.f);
	Move->MaxStepHeight = 45.f;
	Move->GetNavAgentPropertiesRef().bCanCrouch = true;
	Move->MaxWalkSpeedCrouched = CrouchSpeed;
	Move->bCanWalkOffLedgesWhenCrouching = true;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 340.f;
	CameraBoom->SocketOffset = FVector(0.f, 45.f, 55.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 12.f;
	CameraBoom->bDoCollisionTest = true;
	CameraBoom->ProbeSize = 14.f;

	ThirdPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ThirdPersonCamera"));
	ThirdPersonCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	ThirdPersonCamera->bUsePawnControlRotation = false;
	ThirdPersonCamera->SetFieldOfView(80.f);

	// First-person camera at an adult eye height (~165 cm above the feet).
	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(12.f, 0.f, 72.f));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->SetFieldOfView(85.f);
	FirstPersonCamera->SetAutoActivate(false);

	CameraMode = CreateDefaultSubobject<UCameraModeComponent>(TEXT("CameraMode"));
	Interaction = CreateDefaultSubobject<UInteractionComponent>(TEXT("Interaction"));

	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));

	BodyMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(IstanbulCharacterPaths::Mesh));
	BodyAnimClass = TSoftClassPtr<UAnimInstance>(FSoftObjectPath(IstanbulCharacterPaths::AnimClass));

	OnFootMappingContext = MakeInputPath<UInputMappingContext>(TEXT(""), TEXT("IMC_OnFoot"));
	MoveAction = MakeInputPath<UInputAction>(TEXT("/Actions"), TEXT("IA_Move"));
	LookAction = MakeInputPath<UInputAction>(TEXT("/Actions"), TEXT("IA_Look"));
	SprintAction = MakeInputPath<UInputAction>(TEXT("/Actions"), TEXT("IA_Sprint"));
	JumpAction = MakeInputPath<UInputAction>(TEXT("/Actions"), TEXT("IA_Jump"));
	CrouchAction = MakeInputPath<UInputAction>(TEXT("/Actions"), TEXT("IA_Crouch"));
	InteractAction = MakeInputPath<UInputAction>(TEXT("/Actions"), TEXT("IA_Interact"));
	ToggleCameraAction = MakeInputPath<UInputAction>(TEXT("/Actions"), TEXT("IA_ToggleCamera"));
	LookBehindAction = MakeInputPath<UInputAction>(TEXT("/Actions"), TEXT("IA_LookBehind"));
}

void AIstanbulCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	USkeletalMeshComponent* MeshComp = GetMesh();
	if (MeshComp && !MeshComp->GetSkeletalMeshAsset() && !BodyMesh.IsNull())
	{
		if (USkeletalMesh* LoadedMesh = BodyMesh.LoadSynchronous())
		{
			MeshComp->SetSkeletalMeshAsset(LoadedMesh);
			if (UClass* AnimClass = BodyAnimClass.LoadSynchronous())
			{
				MeshComp->SetAnimInstanceClass(AnimClass);
			}
		}
		else
		{
			UE_LOG(LogIstanbul, Warning, TEXT("Character body mesh not found (%s). Running without a visible body."), *BodyMesh.ToString());
		}
	}

	CameraMode->Initialize(CameraBoom, ThirdPersonCamera, FirstPersonCamera);
	ApplyMovementSpeed();
}

UInputMappingContext* AIstanbulCharacter::GetOnFootMappingContext() const
{
	return OnFootMappingContext.LoadSynchronous();
}

void AIstanbulCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			if (UInputMappingContext* Context = GetOnFootMappingContext())
			{
				Subsystem->AddMappingContext(Context, 0);
			}
			else
			{
				UE_LOG(LogIstanbul, Error, TEXT("On-foot input mapping context missing: %s. Run Tools/UnrealPython/create_input_assets.py."), *OnFootMappingContext.ToString());
			}
		}
	}
}

void AIstanbulCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		UE_LOG(LogIstanbul, Error, TEXT("AIstanbulCharacter requires UEnhancedInputComponent (check DefaultInput.ini)."));
		return;
	}

	auto Bind = [Input](const TSoftObjectPtr<UInputAction>& Action, ETriggerEvent Event, AIstanbulCharacter* Self, void (AIstanbulCharacter::*Func)(const FInputActionValue&))
	{
		if (UInputAction* Loaded = Action.LoadSynchronous())
		{
			Input->BindAction(Loaded, Event, Self, Func);
		}
		else
		{
			UE_LOG(LogIstanbul, Error, TEXT("Input action missing: %s"), *Action.ToString());
		}
	};

	Bind(MoveAction, ETriggerEvent::Triggered, this, &AIstanbulCharacter::Move);
	Bind(LookAction, ETriggerEvent::Triggered, this, &AIstanbulCharacter::Look);
	Bind(SprintAction, ETriggerEvent::Started, this, &AIstanbulCharacter::SprintStarted);
	Bind(SprintAction, ETriggerEvent::Completed, this, &AIstanbulCharacter::SprintCompleted);
	Bind(JumpAction, ETriggerEvent::Started, this, &AIstanbulCharacter::JumpStarted);
	Bind(JumpAction, ETriggerEvent::Completed, this, &AIstanbulCharacter::JumpCompleted);
	Bind(CrouchAction, ETriggerEvent::Started, this, &AIstanbulCharacter::CrouchPressed);
	Bind(InteractAction, ETriggerEvent::Started, this, &AIstanbulCharacter::InteractPressed);
	Bind(ToggleCameraAction, ETriggerEvent::Started, this, &AIstanbulCharacter::ToggleCameraPressed);
	Bind(LookBehindAction, ETriggerEvent::Started, this, &AIstanbulCharacter::LookBehindStarted);
	Bind(LookBehindAction, ETriggerEvent::Completed, this, &AIstanbulCharacter::LookBehindCompleted);
}

void AIstanbulCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!Controller)
	{
		return;
	}

	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	AddMovementInput(Forward, Axis.Y);
	AddMovementInput(Right, Axis.X);
}

void AIstanbulCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void AIstanbulCharacter::SprintStarted(const FInputActionValue&) { SetSprinting(true); }
void AIstanbulCharacter::SprintCompleted(const FInputActionValue&) { SetSprinting(false); }
void AIstanbulCharacter::JumpStarted(const FInputActionValue&) { Jump(); }
void AIstanbulCharacter::JumpCompleted(const FInputActionValue&) { StopJumping(); }
void AIstanbulCharacter::CrouchPressed(const FInputActionValue&) { ToggleCrouch(); }
void AIstanbulCharacter::ToggleCameraPressed(const FInputActionValue&) { ToggleCameraMode(); }
void AIstanbulCharacter::LookBehindStarted(const FInputActionValue&) { SetLookBehind(true); }
void AIstanbulCharacter::LookBehindCompleted(const FInputActionValue&) { SetLookBehind(false); }

void AIstanbulCharacter::InteractPressed(const FInputActionValue&)
{
	Interaction->TryInteract();
}

void AIstanbulCharacter::SetSprinting(bool bNewSprinting)
{
	bIsSprinting = bNewSprinting;
	if (bIsSprinting && bIsCrouched)
	{
		UnCrouch();
	}
	ApplyMovementSpeed();
}

void AIstanbulCharacter::ToggleCrouch()
{
	if (bIsCrouched)
	{
		UnCrouch();
	}
	else
	{
		SetSprinting(false);
		Crouch();
	}
}

void AIstanbulCharacter::ToggleCameraMode()
{
	CameraMode->ToggleMode();
}

void AIstanbulCharacter::ApplyMovementSpeed()
{
	GetCharacterMovement()->MaxWalkSpeed = bIsSprinting ? SprintSpeed : RunSpeed;
	GetCharacterMovement()->MaxWalkSpeedCrouched = CrouchSpeed;
}

FRotator AIstanbulCharacter::GetViewRotation() const
{
	FRotator ViewRotation = Super::GetViewRotation();
	if (bLookBehind)
	{
		ViewRotation.Yaw += 180.f;
		ViewRotation.Pitch = -ViewRotation.Pitch * 0.25f;
	}
	return ViewRotation;
}
