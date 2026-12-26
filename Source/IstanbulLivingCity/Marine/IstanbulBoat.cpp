// ISTANBUL - A LIVING CITY. Original project code.

#include "Marine/IstanbulBoat.h"

#include "Characters/IstanbulBodyComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "IstanbulLivingCity.h"
#include "Marine/BuoyancyPhysicsComponent.h"
#include "Marine/IstanbulWaterSubsystem.h"
#include "Materials/MaterialInterface.h"
#include "Player/IstanbulCharacter.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "IstanbulBoat"

namespace BoatDims
{
	static const FVector HullExtent(250.f, 105.f, 40.f); // 5.0 x 2.1 x 0.8 m
}

AIstanbulBoat::AIstanbulBoat()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	AutoPossessAI = EAutoPossessAI::Disabled;
	AIControllerClass = nullptr;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	HullBody = CreateDefaultSubobject<UBoxComponent>(TEXT("HullBody"));
	HullBody->InitBoxExtent(BoatDims::HullExtent);
	HullBody->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	HullBody->SetSimulatePhysics(true);
	HullBody->BodyInstance.SetMassOverride(MassKg, true); // no mass update during CDO construction
	HullBody->BodyInstance.COMNudge = FVector(0.f, 0.f, -20.f);
	HullBody->SetLinearDamping(0.05f);
	HullBody->SetAngularDamping(0.8f);
	HullBody->SetCanEverAffectNavigation(false);
	RootComponent = HullBody;

	UStaticMesh* Cube = CubeMesh.Succeeded() ? CubeMesh.Object.Get() : nullptr;
	auto MakeVisual = [this, Cube](const TCHAR* Name, const FVector& Loc, const FRotator& Rot, const FVector& Scale)
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(HullBody);
		if (Cube)
		{
			Comp->SetStaticMesh(Cube);
		}
		Comp->SetRelativeLocationAndRotation(Loc, Rot);
		Comp->SetRelativeScale3D(Scale);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCanEverAffectNavigation(false);
		return Comp;
	};

	HullMesh = MakeVisual(TEXT("HullMesh"), FVector::ZeroVector, FRotator::ZeroRotator, FVector(4.4f, 2.1f, 0.8f));
	HullMesh->SetRelativeLocation(FVector(-30.f, 0.f, 0.f));
	// Pointed bow: a cube rotated 45 deg, half of it sticking out in front of the hull.
	BowMesh = MakeVisual(TEXT("BowMesh"), FVector(190.f, 0.f, 0.f), FRotator(0.f, 45.f, 0.f), FVector(1.485f, 1.485f, 0.8f));
	ConsoleMesh = MakeVisual(TEXT("ConsoleMesh"), FVector(-20.f, 0.f, 85.f), FRotator::ZeroRotator, FVector(0.6f, 0.8f, 0.9f));
	WindshieldMesh = MakeVisual(TEXT("WindshieldMesh"), FVector(18.f, 0.f, 150.f), FRotator(-25.f, 0.f, 0.f), FVector(0.04f, 0.85f, 0.4f));

	DriverSeat = CreateDefaultSubobject<USceneComponent>(TEXT("DriverSeat"));
	DriverSeat->SetupAttachment(HullBody);
	DriverSeat->SetRelativeLocation(FVector(-90.f, 0.f, BoatDims::HullExtent.Z + 92.f));

	PropellerPoint = CreateDefaultSubobject<USceneComponent>(TEXT("PropellerPoint"));
	PropellerPoint->SetupAttachment(HullBody);
	PropellerPoint->SetRelativeLocation(FVector(-BoatDims::HullExtent.X - 10.f, 0.f, -BoatDims::HullExtent.Z - 5.f));

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(HullBody);
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 140.f));
	CameraBoom->bUsePawnControlRotation = false;
	CameraBoom->bInheritPitch = false;
	CameraBoom->bInheritRoll = false;
	CameraBoom->bInheritYaw = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 6.f;
	CameraBoom->bEnableCameraRotationLag = true;
	CameraBoom->CameraRotationLagSpeed = 4.f;
	CameraBoom->bDoCollisionTest = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(80.f);

	auto MakeNavLight = [this](const TCHAR* Name, const FVector& Loc, const FLinearColor& Color)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(Name);
		Light->SetupAttachment(HullBody);
		Light->SetRelativeLocation(Loc);
		Light->SetLightColor(Color);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetAttenuationRadius(600.f);
		Light->SetCastShadows(false);
		return Light;
	};
	PortLight = MakeNavLight(TEXT("PortLight"), FVector(170.f, -100.f, 50.f), FLinearColor(1.f, 0.05f, 0.03f));
	StarboardLight = MakeNavLight(TEXT("StarboardLight"), FVector(170.f, 100.f, 50.f), FLinearColor(0.05f, 1.f, 0.2f));
	SternLight = MakeNavLight(TEXT("SternLight"), FVector(-245.f, 0.f, 120.f), FLinearColor::White);

	Buoyancy = CreateDefaultSubobject<UBuoyancyPhysicsComponent>(TEXT("Buoyancy"));
	const float Z = -BoatDims::HullExtent.Z;
	for (const float X : { -230.f, -80.f, 80.f, 230.f })
	{
		for (const float Y : { -95.f, 95.f })
		{
			Buoyancy->SamplePoints.Add(FVector(X, Y, Z));
		}
	}

	BoatMappingContext = TSoftObjectPtr<UInputMappingContext>(FSoftObjectPath(TEXT("/Game/Input/IMC_Boat.IMC_Boat")));
	auto AddAction = [this](const TCHAR* Key, const TCHAR* Asset)
	{
		Actions.Add(Key, TSoftObjectPtr<UInputAction>(FSoftObjectPath(FString::Printf(TEXT("/Game/Input/Actions/%s.%s"), Asset, Asset))));
	};
	AddAction(TEXT("Throttle"), TEXT("IA_BoatThrottle"));
	AddAction(TEXT("Steer"), TEXT("IA_BoatSteer"));
	AddAction(TEXT("Neutral"), TEXT("IA_BoatNeutral"));
	AddAction(TEXT("Exit"), TEXT("IA_ExitVehicle"));
	AddAction(TEXT("Dock"), TEXT("IA_DockInteract"));
	AddAction(TEXT("Camera"), TEXT("IA_ToggleCamera"));
	AddAction(TEXT("Look"), TEXT("IA_Look"));
	AddAction(TEXT("Horn"), TEXT("IA_Horn"));
	AddAction(TEXT("NavLights"), TEXT("IA_NavLights"));
	AddAction(TEXT("Engine"), TEXT("IA_ToggleEngine"));
	AddAction(TEXT("LookBehind"), TEXT("IA_LookBehind"));
}

void AIstanbulBoat::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	Buoyancy->SetTarget(HullBody);

	auto ApplyMaterial = [](UStaticMeshComponent* Comp, const TCHAR* Path)
	{
		if (UMaterialInterface* Mat = Cast<UMaterialInterface>(FSoftObjectPath(Path).TryLoad()))
		{
			Comp->SetMaterial(0, Mat);
		}
	};
	ApplyMaterial(HullMesh, TEXT("/Game/Materials/Dev/MI_Dev_HullWhite.MI_Dev_HullWhite"));
	ApplyMaterial(BowMesh, TEXT("/Game/Materials/Dev/MI_Dev_HullWhite.MI_Dev_HullWhite"));
	ApplyMaterial(ConsoleMesh, TEXT("/Game/Materials/Dev/MI_Dev_HullBlue.MI_Dev_HullBlue"));
	ApplyMaterial(WindshieldMesh, TEXT("/Game/Materials/Dev/MI_Dev_DarkGlass.MI_Dev_DarkGlass"));

	ApplyCameraMode();
	ApplyNavLights();
}

// ------------------------------------------------------------------ simulation

void AIstanbulBoat::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ThrottleLever = FMath::Clamp(ThrottleLever + ThrottleInput * ThrottleRate * DeltaSeconds, -1.f, 1.f);
	Steer = FMath::FInterpTo(Steer, SteerInput, DeltaSeconds, 4.f);

	// Mouse look offset returns behind the boat after a short idle period.
	if (FPlatformTime::Seconds() - LastLookTime > 2.5)
	{
		LookOffset = FMath::RInterpTo(LookOffset, FRotator::ZeroRotator, DeltaSeconds, 1.5f);
	}
	if (CameraMode != EBoatCameraMode::Helm)
	{
		CameraBoom->SetRelativeRotation(FRotator(-12.f + LookOffset.Pitch, LookOffset.Yaw + (bLookBehind ? 180.f : 0.f), 0.f));
	}
	else
	{
		CameraBoom->SetRelativeRotation(FRotator(LookOffset.Pitch, LookOffset.Yaw + (bLookBehind ? 180.f : 0.f), 0.f));
	}

	if (!HullBody->IsSimulatingPhysics())
	{
		return;
	}

	const UIstanbulWaterSubsystem* Water = UIstanbulWaterSubsystem::Get(this);
	const FVector PropLocation = PropellerPoint->GetComponentLocation();
	float SurfaceZ = 0.f;
	const bool bPropInWater = Water && Water->GetWaterSurfaceZ(PropLocation, SurfaceZ) && PropLocation.Z < SurfaceZ;

	const FVector Forward = HullBody->GetForwardVector();
	if (bEngineRunning && FMath::Fmod(GetWorld()->GetTimeSeconds(), 1.0) < DeltaSeconds)
	{
		UE_LOG(LogIstanbul, Verbose, TEXT("%s: lever %.2f, prop in water %d (prop Z %.1f, surface %.1f), speed %.1f cm/s, awake %d"),
			*GetName(), ThrottleLever, bPropInWater ? 1 : 0, PropLocation.Z, SurfaceZ, HullBody->GetPhysicsLinearVelocity().Size(), HullBody->RigidBodyIsAwake() ? 1 : 0);
	}
	if (bEngineRunning && bPropInWater && !FMath::IsNearlyZero(ThrottleLever))
	{
		const float Scale = ThrottleLever > 0.f ? ThrottleLever : ThrottleLever * ReverseThrustScale;
		const FVector FlatForward = FVector(Forward.X, Forward.Y, 0.f).GetSafeNormal();
		HullBody->AddForceAtLocation(FlatForward * MaxThrust * Scale, PropLocation);
	}

	if (Buoyancy->IsInWater())
	{
		const float ForwardSpeed = FVector::DotProduct(HullBody->GetPhysicsLinearVelocity(), Forward);
		float Authority = FMath::Clamp(ForwardSpeed / RudderReferenceSpeed, -1.f, 1.f);
		if (bEngineRunning && bPropInWater)
		{
			Authority += 0.25f * ThrottleLever; // prop wash over the rudder
		}
		const float YawAccel = Steer * RudderYawAccel * Authority;
		// Lean slightly into the turn.
		const float RollAccel = -Steer * FMath::Abs(Authority) * 0.25f;
		HullBody->AddTorqueInRadians(FVector(0.f, 0.f, YawAccel) + Forward * RollAccel, NAME_None, /*bAccelChange*/ true);
	}
}

float AIstanbulBoat::GetSpeedKnots() const
{
	return HullBody->GetPhysicsLinearVelocity().Size() * 0.0194384f;
}

float AIstanbulBoat::GetSubmergedFraction() const
{
	return Buoyancy->GetSubmergedFraction();
}

void AIstanbulBoat::SetEngineRunning(bool bRunning)
{
	if (bEngineRunning == bRunning)
	{
		return;
	}
	bEngineRunning = bRunning;
	if (!bEngineRunning)
	{
		ThrottleLever = 0.f;
	}
	UE_LOG(LogIstanbul, Log, TEXT("%s engine %s"), *GetName(), bEngineRunning ? TEXT("started") : TEXT("stopped"));
}

void AIstanbulBoat::ResetTransform(const FVector& Location, const FRotator& Rotation)
{
	HullBody->SetWorldLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::ResetPhysics);
	HullBody->SetPhysicsLinearVelocity(FVector::ZeroVector);
	HullBody->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
}

// ------------------------------------------------------------------ boarding

FText AIstanbulBoat::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return LOCTEXT("Board", "Tekneye bin");
}

bool AIstanbulBoat::CanInteract_Implementation(AActor* Interactor) const
{
	const AIstanbulCharacter* Character = Cast<AIstanbulCharacter>(Interactor);
	return Character && !Driver.IsValid() && !Character->GetCurrentVehicle();
}

void AIstanbulBoat::Interact_Implementation(AActor* Interactor)
{
	AIstanbulCharacter* Character = Cast<AIstanbulCharacter>(Interactor);
	APlayerController* PC = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	if (!PC || Driver.IsValid())
	{
		return;
	}

	Driver = Character;
	Character->EnterVehicleSeat(DriverSeat);
	ApplyCameraMode();
	PC->Possess(this);
	PC->SetViewTarget(Character);
	PC->SetViewTargetWithBlend(this, 0.6f, VTBlend_EaseInOut, 2.f);
	UE_LOG(LogIstanbul, Log, TEXT("%s boarded %s"), *Character->GetName(), *GetName());
}

bool AIstanbulBoat::IsCapsuleSpotFree(const FVector& Location) const
{
	const AIstanbulCharacter* Character = Driver.Get();
	const float Radius = Character ? Character->GetCapsuleComponent()->GetScaledCapsuleRadius() : 35.f;
	const float HalfHeight = Character ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BoatExitCheck), false, this);
	if (Character)
	{
		Params.AddIgnoredActor(Character);
	}
	return !GetWorld()->OverlapBlockingTestByChannel(Location, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, HalfHeight), Params);
}

bool AIstanbulBoat::FindDockExit(FVector& OutLocation) const
{
	UWorld* World = GetWorld();
	const FVector BoatLocation = GetActorLocation();
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BoatDockSearch), false, this);

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, BoatLocation, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(DockSearchRadius), Params);

	const float HalfHeight = Driver.IsValid() ? Driver->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	float BestDistSq = TNumericLimits<float>::Max();
	bool bFound = false;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		const UPrimitiveComponent* Comp = Overlap.GetComponent();
		const AActor* DockActor = Comp ? Comp->GetOwner() : nullptr;
		if (!DockActor || !DockActor->ActorHasTag(TEXT("Dock")))
		{
			continue;
		}
		const FBox Box = Comp->Bounds.GetBox();
		const float Inset = 60.f;
		const FVector Candidate(
			FMath::Clamp(BoatLocation.X, Box.Min.X + Inset, Box.Max.X - Inset),
			FMath::Clamp(BoatLocation.Y, Box.Min.Y + Inset, Box.Max.Y - Inset),
			Box.Max.Z + HalfHeight + 5.f);
		const float DistSq = FVector::DistSquared2D(Candidate, BoatLocation);
		if (DistSq < BestDistSq && IsCapsuleSpotFree(Candidate))
		{
			BestDistSq = DistSq;
			OutLocation = Candidate;
			bFound = true;
		}
	}
	if (bFound)
	{
		return true;
	}

	// No authored dock nearby: accept any walkable quay or shore surface a little above the water next to the boat.
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(BoatShoreSearch), true, this);
	if (Driver.IsValid())
	{
		TraceParams.AddIgnoredActor(Driver.Get());
	}
	for (const float Radius : { 260.f, 380.f, 500.f, DockSearchRadius })
	{
		for (int32 Step = 0; Step < 16; ++Step)
		{
			const float Angle = Step * (2.f * PI / 16.f);
			const FVector Point = BoatLocation + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Radius;
			FHitResult Hit;
			if (!World->LineTraceSingleByChannel(Hit, Point + FVector(0, 0, 450.f), Point - FVector(0, 0, 60.f), ECC_Visibility, TraceParams) || Hit.bStartPenetrating)
			{
				continue;
			}
			const float Rise = Hit.ImpactPoint.Z - BoatLocation.Z;
			if (Hit.ImpactNormal.Z < 0.75f || Rise < 30.f || Rise > 380.f)
			{
				continue;
			}
			const FVector Candidate = Hit.ImpactPoint + FVector(0, 0, HalfHeight + 5.f);
			const float DistSq = FVector::DistSquared2D(Candidate, BoatLocation);
			if (DistSq < BestDistSq && IsCapsuleSpotFree(Candidate))
			{
				BestDistSq = DistSq;
				OutLocation = Candidate;
				bFound = true;
			}
		}
		if (bFound)
		{
			break;
		}
	}
	return bFound;
}

bool AIstanbulBoat::FindWaterExit(FVector& OutLocation) const
{
	const UIstanbulWaterSubsystem* Water = UIstanbulWaterSubsystem::Get(this);
	if (!Water)
	{
		return false;
	}
	const FVector Base = GetActorLocation();
	const FVector Right = FVector(GetActorRightVector().X, GetActorRightVector().Y, 0.f).GetSafeNormal();
	const FVector Forward = FVector(GetActorForwardVector().X, GetActorForwardVector().Y, 0.f).GetSafeNormal();
	const float Side = BoatDims::HullExtent.Y + 80.f;
	const FVector Offsets[] = { Right * Side, -Right * Side, -Forward * (BoatDims::HullExtent.X + 90.f), Right * (Side + 100.f), -Right * (Side + 100.f) };

	for (const FVector& Offset : Offsets)
	{
		FVector Candidate = Base + Offset;
		float SurfaceZ = 0.f;
		if (!Water->GetWaterSurfaceZ(Candidate, SurfaceZ))
		{
			continue;
		}
		Candidate.Z = SurfaceZ - 30.f;
		if (IsCapsuleSpotFree(Candidate))
		{
			OutLocation = Candidate;
			return true;
		}
	}
	return false;
}

bool AIstanbulBoat::RequestExit(bool bDockOnly)
{
	AIstanbulCharacter* Character = Driver.Get();
	if (!Character)
	{
		return false;
	}

	FVector ExitLocation;
	bool bFound = FindDockExit(ExitLocation);
	if (!bFound && !bDockOnly)
	{
		bFound = FindWaterExit(ExitLocation);
	}
	if (!bFound)
	{
		UE_LOG(LogIstanbul, Log, TEXT("%s: no safe exit location found (dock only: %d)"), *GetName(), bDockOnly ? 1 : 0);
		return false;
	}

	AController* OwningController = GetController();
	ThrottleInput = 0.f;
	SteerInput = 0.f;
	ThrottleLever = 0.f;
	bLookBehind = false;
	Driver.Reset();

	Character->GetBody()->SetBodyHidden(false);
	Character->ExitVehicleAt(ExitLocation, GetActorRotation());
	if (OwningController)
	{
		OwningController->Possess(Character);
		if (APlayerController* PC = Cast<APlayerController>(OwningController))
		{
			PC->SetControlRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
			PC->SetViewTarget(this);
			PC->SetViewTargetWithBlend(Character, 0.5f, VTBlend_EaseInOut, 2.f);
		}
	}
	UE_LOG(LogIstanbul, Log, TEXT("%s left %s at %s"), *Character->GetName(), *GetName(), *ExitLocation.ToCompactString());
	return true;
}

// ------------------------------------------------------------------ input

void AIstanbulBoat::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	UInputMappingContext* Context = BoatMappingContext.LoadSynchronous();
	if (!Context)
	{
		UE_LOG(LogIstanbul, Error, TEXT("Boat mapping context missing: %s"), *BoatMappingContext.ToString());
		return;
	}
	if (APlayerController* OldPC = Cast<APlayerController>(PreviousController))
	{
		if (OldPC != Controller)
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(OldPC->GetLocalPlayer()))
			{
				Subsystem->RemoveMappingContext(Context);
			}
		}
	}
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(Context, 0);
		}
	}
}

void AIstanbulBoat::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		return;
	}

	auto Bind = [this, Input](FName Key, ETriggerEvent Event, void (AIstanbulBoat::*Func)(const FInputActionValue&))
	{
		const TSoftObjectPtr<UInputAction>* Soft = Actions.Find(Key);
		UInputAction* Action = Soft ? Soft->LoadSynchronous() : nullptr;
		if (Action)
		{
			Input->BindAction(Action, Event, this, Func);
		}
		else
		{
			UE_LOG(LogIstanbul, Error, TEXT("Boat input action missing: %s"), *Key.ToString());
		}
	};

	Bind(TEXT("Throttle"), ETriggerEvent::Triggered, &AIstanbulBoat::ThrottleTriggered);
	Bind(TEXT("Throttle"), ETriggerEvent::Completed, &AIstanbulBoat::ThrottleCompleted);
	Bind(TEXT("Steer"), ETriggerEvent::Triggered, &AIstanbulBoat::SteerTriggered);
	Bind(TEXT("Steer"), ETriggerEvent::Completed, &AIstanbulBoat::SteerCompleted);
	Bind(TEXT("Neutral"), ETriggerEvent::Started, &AIstanbulBoat::NeutralPressed);
	Bind(TEXT("Exit"), ETriggerEvent::Started, &AIstanbulBoat::ExitPressed);
	Bind(TEXT("Dock"), ETriggerEvent::Started, &AIstanbulBoat::DockPressed);
	Bind(TEXT("Camera"), ETriggerEvent::Started, &AIstanbulBoat::CameraPressed);
	Bind(TEXT("Look"), ETriggerEvent::Triggered, &AIstanbulBoat::LookTriggered);
	Bind(TEXT("Horn"), ETriggerEvent::Started, &AIstanbulBoat::HornPressed);
	Bind(TEXT("NavLights"), ETriggerEvent::Started, &AIstanbulBoat::NavLightsPressed);
	Bind(TEXT("Engine"), ETriggerEvent::Started, &AIstanbulBoat::EnginePressed);
	Bind(TEXT("LookBehind"), ETriggerEvent::Started, &AIstanbulBoat::LookBehindStarted);
	Bind(TEXT("LookBehind"), ETriggerEvent::Completed, &AIstanbulBoat::LookBehindCompleted);
}

void AIstanbulBoat::ThrottleTriggered(const FInputActionValue& Value) { SetThrottleInput(Value.Get<float>()); }
void AIstanbulBoat::ThrottleCompleted(const FInputActionValue&) { SetThrottleInput(0.f); }
void AIstanbulBoat::SteerTriggered(const FInputActionValue& Value) { SetSteerInput(Value.Get<float>()); }
void AIstanbulBoat::SteerCompleted(const FInputActionValue&) { SetSteerInput(0.f); }
void AIstanbulBoat::NeutralPressed(const FInputActionValue&) { ThrottleLever = 0.f; }
void AIstanbulBoat::ExitPressed(const FInputActionValue&) { RequestExit(false); }
void AIstanbulBoat::DockPressed(const FInputActionValue&) { RequestExit(true); }
void AIstanbulBoat::EnginePressed(const FInputActionValue&) { ToggleEngine(); }
void AIstanbulBoat::LookBehindStarted(const FInputActionValue&) { bLookBehind = true; }
void AIstanbulBoat::LookBehindCompleted(const FInputActionValue&) { bLookBehind = false; }

void AIstanbulBoat::CameraPressed(const FInputActionValue&)
{
	CameraMode = static_cast<EBoatCameraMode>((static_cast<uint8>(CameraMode) + 1) % 3);
	ApplyCameraMode();
}

void AIstanbulBoat::LookTriggered(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	LookOffset.Yaw = FRotator::NormalizeAxis(LookOffset.Yaw + Axis.X);
	LookOffset.Pitch = FMath::Clamp(LookOffset.Pitch + Axis.Y, -40.f, 30.f);
	LastLookTime = FPlatformTime::Seconds();
}

void AIstanbulBoat::HornPressed(const FInputActionValue&)
{
	// No original horn sound asset exists yet (tracked in KNOWN_ISSUES.md).
	UE_LOG(LogIstanbul, Log, TEXT("%s: horn"), *GetName());
}

void AIstanbulBoat::NavLightsPressed(const FInputActionValue&)
{
	bNavLightsOn = !bNavLightsOn;
	ApplyNavLights();
}

void AIstanbulBoat::ApplyNavLights()
{
	const float Intensity = bNavLightsOn ? 25.f : 0.f;
	for (UPointLightComponent* Light : { PortLight.Get(), StarboardLight.Get(), SternLight.Get() })
	{
		Light->SetIntensity(Intensity);
		Light->SetVisibility(bNavLightsOn);
	}
}

void AIstanbulBoat::ApplyCameraMode()
{
	// The helm camera sits at the driver's eyes: hide the driver's body in that view only.
	if (AIstanbulCharacter* Character = Driver.Get())
	{
		Character->GetBody()->SetBodyHidden(CameraMode == EBoatCameraMode::Helm);
	}

	switch (CameraMode)
	{
	case EBoatCameraMode::CloseChase:
		CameraBoom->TargetArmLength = 700.f;
		CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 140.f));
		CameraBoom->bEnableCameraLag = true;
		CameraBoom->bDoCollisionTest = true;
		break;
	case EBoatCameraMode::FarChase:
		CameraBoom->TargetArmLength = 1200.f;
		CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 220.f));
		CameraBoom->bEnableCameraLag = true;
		CameraBoom->bDoCollisionTest = true;
		break;
	case EBoatCameraMode::Helm:
		CameraBoom->TargetArmLength = 0.f;
		CameraBoom->SetRelativeLocation(FVector(-80.f, 0.f, BoatDims::HullExtent.Z + 165.f));
		CameraBoom->bEnableCameraLag = false;
		CameraBoom->bDoCollisionTest = false;
		break;
	}
}

#undef LOCTEXT_NAMESPACE
