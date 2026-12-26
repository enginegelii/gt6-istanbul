// ISTANBUL - A LIVING CITY. Original project code.

#include "Player/IstanbulCharacter.h"

#include "Camera/CameraComponent.h"
#include "Camera/CameraModeComponent.h"
#include "Characters/IstanbulBodyComponent.h"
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
#include "Marine/IstanbulWaterVolume.h"
#include "Player/IstanbulCharacterMovementComponent.h"
#include "Vehicles/IstanbulVehicle.h"
#include "Engine/World.h"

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

AIstanbulCharacter::AIstanbulCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UIstanbulCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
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
	BodyVisual = CreateDefaultSubobject<UIstanbulBodyComponent>(TEXT("BodyVisual"));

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
	EnterVehicleAction = MakeInputPath<UInputAction>(TEXT("/Actions"), TEXT("IA_EnterVehicle"));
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

void AIstanbulCharacter::BeginPlay()
{
	Super::BeginPlay();
	BodyVisual->Setup(GetMesh(), 0, true);
	CameraMode->RefreshBodyVisibility();
}

void AIstanbulCharacter::SitDownAt(const FVector& PelvisLocation, const FRotator& Facing, float PelvisHeightAboveGround)
{
	if (bSitting || CurrentVehicle.IsValid() || IsSwimming())
	{
		return;
	}
	SetSprinting(false);
	if (bIsCrouched)
	{
		UnCrouch();
	}
	StandLocation = GetActorLocation();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);
	SetActorLocationAndRotation(PelvisLocation, FRotator(0.f, Facing.Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	bSitting = true;
	SitTime = FPlatformTime::Seconds();
	BodyVisual->BeginSeatedPose();
	FIstanbulSeatedPose Pose;
	const float Ankle = -PelvisHeightAboveGround + 9.f;
	Pose.FootL = FVector(44.f, -13.f, Ankle);
	Pose.FootR = FVector(47.f, 14.f, Ankle);
	Pose.HandL = FVector(30.f, -15.f, 3.f);   // resting on the thighs
	Pose.HandR = FVector(28.f, 16.f, 3.f);
	Pose.TorsoLeanDeg = -9.f;                 // leaning on the backrest
	Pose.HeadPitchDeg = 2.f;
	Pose.FingerCurl = 0.3f;
	Pose.KneeSpread = 0.18f;
	BodyVisual->UpdateSeatedPose(Pose);
	UE_LOG(LogIstanbul, Log, TEXT("%s sat down"), *GetName());
}

void AIstanbulCharacter::StandUp()
{
	if (!bSitting)
	{
		return;
	}
	bSitting = false;
	BodyVisual->EndSeatedPose();
	SetActorLocation(StandLocation, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorEnableCollision(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	UE_LOG(LogIstanbul, Log, TEXT("%s stood up"), *GetName());
}

UInputMappingContext* AIstanbulCharacter::GetOnFootMappingContext() const
{
	return OnFootMappingContext.LoadSynchronous();
}

void AIstanbulCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	if (APlayerController* OldPC = Cast<APlayerController>(PreviousController))
	{
		if (OldPC != Controller)
		{
			if (UEnhancedInputLocalPlayerSubsystem* OldSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(OldPC->GetLocalPlayer()))
			{
				if (UInputMappingContext* Context = GetOnFootMappingContext())
				{
					OldSubsystem->RemoveMappingContext(Context);
				}
			}
		}
	}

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
	Bind(JumpAction, ETriggerEvent::Triggered, this, &AIstanbulCharacter::JumpHeld);
	Bind(CrouchAction, ETriggerEvent::Started, this, &AIstanbulCharacter::CrouchPressed);
	Bind(CrouchAction, ETriggerEvent::Triggered, this, &AIstanbulCharacter::CrouchHeld);
	Bind(EnterVehicleAction, ETriggerEvent::Started, this, &AIstanbulCharacter::EnterVehiclePressed);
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
	if (bSitting)
	{
		if (Axis.SizeSquared() > 0.25f && FPlatformTime::Seconds() - SitTime > 0.6)
		{
			StandUp();
		}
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
void AIstanbulCharacter::JumpStarted(const FInputActionValue&)
{
	if (IsSwimming())
	{
		TryClimbOutOfWater();
		return;
	}
	Jump();
}

void AIstanbulCharacter::JumpCompleted(const FInputActionValue&) { StopJumping(); }

void AIstanbulCharacter::JumpHeld(const FInputActionValue&)
{
	if (IsSwimming())
	{
		AddMovementInput(FVector::UpVector, 1.f); // swim upward
	}
}

void AIstanbulCharacter::CrouchPressed(const FInputActionValue&)
{
	if (!IsSwimming())
	{
		ToggleCrouch();
	}
}

void AIstanbulCharacter::CrouchHeld(const FInputActionValue&)
{
	if (IsSwimming())
	{
		AddMovementInput(FVector::UpVector, -1.f); // dive
	}
}

void AIstanbulCharacter::EnterVehiclePressed(const FInputActionValue&)
{
	Interaction->TryInteractWith(UIstanbulVehicle::StaticClass());
}

bool AIstanbulCharacter::IsSwimming() const
{
	return GetCharacterMovement() && GetCharacterMovement()->IsSwimming();
}

bool AIstanbulCharacter::TryClimbOutOfWater()
{
	UWorld* World = GetWorld();
	const AIstanbulWaterVolume* Water = Cast<AIstanbulWaterVolume>(GetCharacterMovement()->GetPhysicsVolume());
	if (!World || !Water || !IsSwimming())
	{
		return false;
	}

	const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float SurfaceZ = Water->GetSurfaceZ();
	const FRotator Yaw(0.f, (Controller ? Controller->GetControlRotation() : GetActorRotation()).Yaw, 0.f);
	const FVector Forward = Yaw.Vector();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(IstanbulClimbOut), false, this);
	// Probe a few distances in front for a walkable top surface within reach above the water.
	for (const float Reach : { 50.f, 80.f, 110.f })
	{
		const FVector XY = GetActorLocation() + Forward * (Radius + Reach);
		const FVector Start(XY.X, XY.Y, SurfaceZ + 200.f);
		const FVector End(XY.X, XY.Y, SurfaceZ - 40.f);
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
		{
			continue;
		}
		if (Hit.ImpactNormal.Z < 0.7f || Hit.ImpactPoint.Z < SurfaceZ - 20.f || Hit.ImpactPoint.Z > SurfaceZ + 170.f)
		{
			continue;
		}
		const FVector Target = Hit.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 3.f) + Forward * 15.f;
		const bool bBlocked = World->OverlapBlockingTestByChannel(Target, FQuat::Identity, ECC_Pawn,
			FCollisionShape::MakeCapsule(Radius, HalfHeight), Params);
		if (bBlocked)
		{
			continue;
		}
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		SetActorLocationAndRotation(Target, Yaw, false, nullptr, ETeleportType::TeleportPhysics);
		UE_LOG(LogIstanbul, Log, TEXT("Climbed out of the water onto %s"), *GetNameSafe(Hit.GetActor()));
		return true;
	}
	return false;
}

void AIstanbulCharacter::EnterVehicleSeat(USceneComponent* Seat)
{
	if (!Seat)
	{
		return;
	}
	SetSprinting(false);
	SetLookBehind(false);
	if (bIsCrouched)
	{
		UnCrouch();
	}
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);
	AttachToComponent(Seat, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	CurrentVehicle = Seat->GetOwner();
}

void AIstanbulCharacter::ExitVehicleAt(const FVector& Location, const FRotator& Rotation)
{
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	SetActorEnableCollision(true);
	SetActorLocationAndRotation(Location, FRotator(0.f, Rotation.Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	CurrentVehicle = nullptr;
}
void AIstanbulCharacter::ToggleCameraPressed(const FInputActionValue&) { ToggleCameraMode(); }
void AIstanbulCharacter::LookBehindStarted(const FInputActionValue&) { SetLookBehind(true); }
void AIstanbulCharacter::LookBehindCompleted(const FInputActionValue&) { SetLookBehind(false); }

void AIstanbulCharacter::InteractPressed(const FInputActionValue&)
{
	if (bSitting)
	{
		StandUp();
		return;
	}
	Interaction->TryInteract();
}

void AIstanbulCharacter::SetSprinting(bool bNewSprinting)
{
	bIsSprinting = bNewSprinting;
	if (bIsSprinting && bIsCrouched && !IsSwimming())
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
	GetCharacterMovement()->MaxSwimSpeed = bIsSprinting ? FastSwimSpeed : SwimSpeed;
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
