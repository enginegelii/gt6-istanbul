// ISTANBUL - A LIVING CITY. Original project code.

#include "Vehicles/IstanbulCar.h"

#include "Audio/IstanbulAudioSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Characters/IstanbulBodyComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/LocalPlayer.h"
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
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Player/IstanbulCharacter.h"
#include "Sound/SoundBase.h"
#include "Traffic/TrafficWorldSubsystem.h"

#define LOCTEXT_NAMESPACE "IstanbulCar"

namespace CarConst
{
	const float SuspensionTravel = 13.f; // cm, each way around the rest length
	const float RestLength = 22.f;
	const float KmhToCms = 27.7778f;
}

FIstanbulCarSpec AIstanbulCar::MakeSpec(EIstanbulCarType Type)
{
	// Dimensions follow Tools/City/vehicles.py (SPECS). Keep both in sync.
	FIstanbulCarSpec S;
	auto Dim = [&S](const TCHAR* Mesh, float L, float W, float H, float Wheelbase, float R)
	{
		S.MeshName = Mesh;
		const float FrontOverhang = (L - Wheelbase) * 0.5f * 0.92f;
		S.FrontAxleX = (L * 0.5f - FrontOverhang) * 100.f;
		S.RearAxleX = S.FrontAxleX - Wheelbase * 100.f;
		S.HalfTrack = (W - 0.30f) * 50.f;
		S.WheelRadius = R * 100.f;
		const float Bottom = R * 100.f + 8.f;
		S.BodyExtent = FVector(L * 50.f - 4.f, W * 50.f - 2.f, (H * 100.f - Bottom) * 0.5f);
		S.BodyCenterZ = Bottom + S.BodyExtent.Z;
	};
	switch (Type)
	{
	case EIstanbulCarType::Sedan:
		Dim(TEXT("CAR_sedan"), 4.62f, 1.80f, 1.44f, 2.72f, 0.32f);
		S.Seat = FVector(-29.f, -36.f, 62.f); S.MassKg = 1420.f; S.PowerKW = 110.f; S.PeakForceN = 6200.f; S.TopSpeedKmh = 205.f; S.Grip = 1.02f; S.SuspensionHz = 1.5f;
		break;
	case EIstanbulCarType::Taxi:
		Dim(TEXT("CAR_taxi"), 4.62f, 1.80f, 1.44f, 2.72f, 0.32f);
		S.Seat = FVector(-29.f, -36.f, 62.f); S.MassKg = 1480.f; S.PowerKW = 88.f; S.PeakForceN = 5600.f; S.TopSpeedKmh = 180.f; S.Grip = 0.98f; S.SuspensionHz = 1.4f;
		break;
	case EIstanbulCarType::SUV:
		Dim(TEXT("CAR_suv"), 4.66f, 1.90f, 1.70f, 2.78f, 0.37f);
		S.Seat = FVector(-17.f, -38.f, 78.f); S.MassKg = 1950.f; S.PowerKW = 150.f; S.PeakForceN = 8200.f; S.TopSpeedKmh = 200.f; S.Grip = 0.95f; S.SuspensionHz = 1.3f;
		S.Drive = ECarDrive::All; S.MaxSteerDeg = 34.f;
		break;
	case EIstanbulCarType::Van:
		Dim(TEXT("CAR_van"), 5.45f, 2.02f, 2.42f, 3.40f, 0.36f);
		S.Seat = FVector(112.f, -45.f, 105.f); S.MassKg = 2450.f; S.PowerKW = 96.f; S.PeakForceN = 7400.f; S.TopSpeedKmh = 150.f; S.Grip = 0.88f; S.SuspensionHz = 1.35f;
		S.Drive = ECarDrive::Rear; S.MaxSteerDeg = 38.f;
		break;
	case EIstanbulCarType::Bus:
		Dim(TEXT("CAR_bus"), 11.9f, 2.55f, 3.10f, 5.90f, 0.50f);
		S.Seat = FVector(495.f, -70.f, 110.f); S.MassKg = 11500.f; S.PowerKW = 210.f; S.PeakForceN = 26000.f; S.TopSpeedKmh = 95.f; S.Grip = 0.82f; S.SuspensionHz = 1.15f;
		S.Drive = ECarDrive::Rear; S.MaxSteerDeg = 44.f;
		break;
	case EIstanbulCarType::Motorcycle:
		// Dimensions follow Tools/City/vehicles.py (moto). Wheelbase 1.42 m, seat 0.845 m. Mass includes the rider.
		S.MeshName = TEXT("MOTO_body");
		S.bTwoWheeler = true;
		S.FrontAxleX = 71.f; S.RearAxleX = -71.f; S.HalfTrack = 9.f; S.WheelRadius = 31.f;
		S.BodyExtent = FVector(98.f, 20.f, 33.f); S.BodyCenterZ = 72.f;
		S.SteerHead = FVector(48.f, 0.f, 82.f); S.HandGrip = FVector(31.5f, -30.f, 106.f); S.Peg = FVector(-20.f, -25.f, 36.f);
		S.Seat = FVector(-27.f, 0.f, 93.f); // rider's pelvis
		S.MassKg = 265.f; S.PowerKW = 52.f; S.PeakForceN = 2500.f; S.TopSpeedKmh = 185.f; S.Grip = 1.12f; S.SuspensionHz = 2.0f;
		S.Drive = ECarDrive::Rear; S.MaxSteerDeg = 30.f;
		break;
	default:
		Dim(TEXT("CAR_hatch"), 4.02f, 1.76f, 1.47f, 2.55f, 0.31f);
		S.Seat = FVector(-9.f, -36.f, 62.f); S.MassKg = 1140.f; S.PowerKW = 66.f; S.PeakForceN = 4800.f; S.TopSpeedKmh = 172.f; S.Grip = 1.0f; S.SuspensionHz = 1.65f;
		break;
	}
	return S;
}

AIstanbulCar::AIstanbulCar()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	AutoPossessAI = EAutoPossessAI::Disabled;
	AIControllerClass = nullptr;

	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	Body->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	Body->SetSimulatePhysics(true);
	Body->SetLinearDamping(0.02f);
	Body->SetAngularDamping(0.35f);
	Body->SetCanEverAffectNavigation(false);
	Body->SetNotifyRigidBodyCollision(true);
	RootComponent = Body;

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(Body);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyMesh->SetCanEverAffectNavigation(false);

	static const TCHAR* WheelNames[4] = { TEXT("WheelFL"), TEXT("WheelFR"), TEXT("WheelRL"), TEXT("WheelRR") };
	for (int32 i = 0; i < 4; ++i)
	{
		Wheels[i] = CreateDefaultSubobject<UStaticMeshComponent>(WheelNames[i]);
		Wheels[i]->SetupAttachment(Body);
		Wheels[i]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wheels[i]->SetCanEverAffectNavigation(false);
	}

	Fork = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Fork"));
	Fork->SetupAttachment(Body);
	Fork->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fork->SetCanEverAffectNavigation(false);

	EngineAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("EngineAudio"));
	EngineAudio->SetupAttachment(Body);
	EngineAudio->bAutoActivate = false;
	EngineAudio->bAllowSpatialization = true;
	EngineAudio->bOverrideAttenuation = true;
	EngineAudio->AttenuationOverrides.FalloffDistance = 3800.f;
	EngineAudio->AttenuationOverrides.AttenuationShapeExtents = FVector(280.f, 0.f, 0.f);

	DriverSeat = CreateDefaultSubobject<USceneComponent>(TEXT("DriverSeat"));
	DriverSeat->SetupAttachment(Body);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(Body);
	CameraBoom->bUsePawnControlRotation = false;
	CameraBoom->bInheritPitch = false;
	CameraBoom->bInheritRoll = false;
	CameraBoom->bInheritYaw = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 9.f;
	CameraBoom->bEnableCameraRotationLag = true;
	CameraBoom->CameraRotationLagSpeed = 5.f;
	CameraBoom->bDoCollisionTest = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(82.f);

	static const TCHAR* LightNames[2] = { TEXT("HeadlightL"), TEXT("HeadlightR") };
	for (int32 i = 0; i < 2; ++i)
	{
		Headlights[i] = CreateDefaultSubobject<USpotLightComponent>(LightNames[i]);
		Headlights[i]->SetupAttachment(Body);
		Headlights[i]->SetIntensityUnits(ELightUnits::Candelas);
		Headlights[i]->SetIntensity(9000.f);
		Headlights[i]->SetAttenuationRadius(4500.f);
		Headlights[i]->SetInnerConeAngle(18.f);
		Headlights[i]->SetOuterConeAngle(38.f);
		Headlights[i]->SetLightColor(FLinearColor(1.f, 0.95f, 0.85f));
		Headlights[i]->SetCastShadows(false);
		Headlights[i]->SetVisibility(false);
	}

	MappingContext = TSoftObjectPtr<UInputMappingContext>(FSoftObjectPath(TEXT("/Game/Input/IMC_Boat.IMC_Boat")));
	auto AddAction = [this](const TCHAR* Key, const TCHAR* Asset)
	{
		Actions.Add(Key, TSoftObjectPtr<UInputAction>(FSoftObjectPath(FString::Printf(TEXT("/Game/Input/Actions/%s.%s"), Asset, Asset))));
	};
	// The vehicle mapping context is shared with the boat: W/S, A/D, Space, F, V, H, L, R, C mean the same thing in both.
	AddAction(TEXT("Throttle"), TEXT("IA_BoatThrottle"));
	AddAction(TEXT("Steer"), TEXT("IA_BoatSteer"));
	AddAction(TEXT("Handbrake"), TEXT("IA_BoatNeutral"));
	AddAction(TEXT("Exit"), TEXT("IA_ExitVehicle"));
	AddAction(TEXT("Camera"), TEXT("IA_ToggleCamera"));
	AddAction(TEXT("Look"), TEXT("IA_Look"));
	AddAction(TEXT("Horn"), TEXT("IA_Horn"));
	AddAction(TEXT("Lights"), TEXT("IA_NavLights"));
	AddAction(TEXT("Engine"), TEXT("IA_ToggleEngine"));
	AddAction(TEXT("LookBehind"), TEXT("IA_LookBehind"));

	Spec = MakeSpec(CarType);
}

void AIstanbulCar::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplySpec();
}

void AIstanbulCar::BeginPlay()
{
	Super::BeginPlay();
	ApplySpec();
	ApplyCameraMode();
	EngineAudio->SetSound(UIstanbulAudioSubsystem::LoadSound(Spec.bTwoWheeler ? TEXT("SFX_EngineMoto") : TEXT("SFX_EngineCar")));
	Body->OnComponentHit.AddDynamic(this, &AIstanbulCar::OnBodyHit);
	LastYawDeg = GetActorRotation().Yaw;
}

void AIstanbulCar::SetCarType(EIstanbulCarType NewType)
{
	CarType = NewType;
	ApplySpec();
}

void AIstanbulCar::SetPaint(FLinearColor Color)
{
	Paint = Color;
	if (ForkPaintMID)
	{
		ForkPaintMID->SetVectorParameterValue(TEXT("Color"), Paint);
	}
	if (PaintMID)
	{
		PaintMID->SetVectorParameterValue(TEXT("Color"), Paint);
	}
}

void AIstanbulCar::ApplySpec()
{
	Spec = MakeSpec(CarType);
	Body->SetBoxExtent(Spec.BodyExtent, false);
	Body->BodyInstance.SetMassOverride(Spec.MassKg, true);
	// The box origin sits at the body centre; everything else is authored relative to the ground point under the car centre.
	const FVector Ground(0.f, 0.f, -Spec.BodyCenterZ);
	Body->BodyInstance.COMNudge = FVector(4.f, 0.f, -Spec.BodyExtent.Z * 0.55f);
	Body->SetAngularDamping(Spec.bTwoWheeler ? 0.6f : 0.35f);
	if (Body->IsSimulatingPhysics() && HasActorBegunPlay())
	{
		Body->BodyInstance.UpdateMassProperties();
	}

	auto LoadMesh = [](const FName Name) -> UStaticMesh*
	{
		const FString Path = FString::Printf(TEXT("/Game/City/Meshes/SM_Kit_%s.SM_Kit_%s"), *Name.ToString(), *Name.ToString());
		return Cast<UStaticMesh>(FSoftObjectPath(Path).TryLoad());
	};
	if (UStaticMesh* Mesh = LoadMesh(Spec.MeshName))
	{
		BodyMesh->SetStaticMesh(Mesh);
		BodyMesh->SetRelativeLocation(Ground);
		const int32 Slot = BodyMesh->GetMaterialIndex(TEXT("carpaint"));
		if (Slot != INDEX_NONE)
		{
			PaintMID = BodyMesh->CreateDynamicMaterialInstance(Slot);
			if (PaintMID)
			{
				PaintMID->SetVectorParameterValue(TEXT("Color"), Paint);
			}
		}
	}
	UStaticMesh* WheelMesh = LoadMesh(Spec.bTwoWheeler ? TEXT("MOTO_wheel") : TEXT("CAR_wheel"));
	const float WheelScale = Spec.bTwoWheeler ? 1.f : Spec.WheelRadius / 32.f;
	for (int32 i = 0; i < 4; ++i)
	{
		if (WheelMesh)
		{
			Wheels[i]->SetStaticMesh(WheelMesh);
		}
		Wheels[i]->SetRelativeScale3D(FVector(WheelScale, CarType == EIstanbulCarType::Bus ? WheelScale * 1.25f : WheelScale, WheelScale));
		Wheels[i]->SetVisibility(!Spec.bTwoWheeler || i % 2 == 0); // a two-wheeler shows one wheel per axle, on the centre line
		SuspensionLength[i] = CarConst::RestLength;
	}
	Fork->SetStaticMesh(Spec.bTwoWheeler ? LoadMesh(TEXT("MOTO_fork")) : nullptr);
	Fork->SetVisibility(Spec.bTwoWheeler);
	if (Spec.bTwoWheeler)
	{
		const int32 Slot = Fork->GetMaterialIndex(TEXT("carpaint"));
		if (Slot != INDEX_NONE)
		{
			ForkPaintMID = Fork->CreateDynamicMaterialInstance(Slot);
			if (ForkPaintMID)
			{
				ForkPaintMID->SetVectorParameterValue(TEXT("Color"), Paint);
			}
		}
		DriverSeat->SetRelativeLocation(Ground + Spec.Seat);
		for (int32 i = 0; i < 2; ++i)
		{
			Headlights[i]->SetRelativeLocation(Ground + Spec.SteerHead + FVector(22.f, (i == 0 ? -3.f : 3.f), -2.f));
			Headlights[i]->SetRelativeRotation(FRotator(-6.f, 0.f, 0.f));
		}
		if (!Driver.IsValid())
		{
			LeanDeg = -9.f;
		}
		UpdateTwoWheelerVisuals(0.f, 0.f);
		return;
	}
	DriverSeat->SetRelativeLocation(Ground + Spec.Seat + FVector(0.f, 0.f, 30.f));
	for (int32 i = 0; i < 2; ++i)
	{
		Headlights[i]->SetRelativeLocation(Ground + FVector(Spec.BodyExtent.X + 6.f, (i == 0 ? -1.f : 1.f) * Spec.BodyExtent.Y * 0.65f, Spec.WheelRadius + 40.f));
		Headlights[i]->SetRelativeRotation(FRotator(-4.f, 0.f, 0.f));
	}
}

void AIstanbulCar::PlaceLeaned(USceneComponent* Comp, const FVector& LocalFromGround, const FQuat& LocalRotation) const
{
	const float A = FMath::DegreesToRadians(LeanDeg);
	const FQuat LeanQ = FQuat::FindBetweenNormals(FVector::UpVector, FVector(0.f, FMath::Sin(A), FMath::Cos(A)));
	const FVector Ground(0.f, 0.f, -Spec.BodyCenterZ);
	Comp->SetRelativeLocationAndRotation(Ground + LeanQ.RotateVector(LocalFromGround), LeanQ * LocalRotation);
}

void AIstanbulCar::UpdateTwoWheelerVisuals(float SteerDeg, float DeltaSeconds)
{
	// Lean angle from the lateral acceleration the bike is actually pulling: tan(lean) = v * yaw rate / g.
	const float Yaw = GetActorRotation().Yaw;
	if (DeltaSeconds > KINDA_SMALL_NUMBER)
	{
		const float Rate = FRotator::NormalizeAxis(Yaw - LastYawDeg) / DeltaSeconds;
		YawRateDeg = FMath::FInterpTo(YawRateDeg, Rate, DeltaSeconds, 8.f);
		const float Target = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(GetForwardSpeed() * FMath::DegreesToRadians(YawRateDeg), 980.f)), -44.f, 44.f);
		// Parked without a rider, the bike rests on its side stand.
		LeanDeg = FMath::FInterpTo(LeanDeg, !Driver.IsValid() ? -9.f : WheelsOnGround > 0 ? Target : 0.f, DeltaSeconds, 5.f);
		VisualSteerDeg = FMath::FInterpTo(VisualSteerDeg, SteerDeg, DeltaSeconds, 10.f);
	}
	LastYawDeg = Yaw;

	// The fork turns about the raked steering axis (front axle -> steering head).
	const FVector Axle(Spec.FrontAxleX, 0.f, Spec.WheelRadius);
	const FVector Axis = (Spec.SteerHead - Axle).GetSafeNormal();
	FQuat SteerQ(Axis, FMath::DegreesToRadians(VisualSteerDeg));
	if (SteerQ.RotateVector(FVector::ForwardVector).Y * VisualSteerDeg < 0.f)
	{
		SteerQ = FQuat(Axis, -FMath::DegreesToRadians(VisualSteerDeg));
	}
	PlaceLeaned(BodyMesh, FVector::ZeroVector, FQuat::Identity);
	PlaceLeaned(Fork, Spec.SteerHead, SteerQ);
	PlaceLeaned(DriverSeat, Spec.Seat, FQuat::Identity);
	const float FrontTravel = CarConst::RestLength - 0.5f * (SuspensionLength[0] + SuspensionLength[1]);
	const float RearTravel = CarConst::RestLength - 0.5f * (SuspensionLength[2] + SuspensionLength[3]);
	const FVector FrontCentre = Spec.SteerHead + SteerQ.RotateVector(Axle - Spec.SteerHead) + FVector(0.f, 0.f, FMath::Clamp(FrontTravel, -6.f, 6.f) * 0.5f);
	PlaceLeaned(Wheels[0], FrontCentre, SteerQ * FRotator(-FMath::RadiansToDegrees(WheelSpin[0]), 0.f, 0.f).Quaternion());
	PlaceLeaned(Wheels[2], FVector(Spec.RearAxleX, 0.f, Spec.WheelRadius + FMath::Clamp(RearTravel, -6.f, 6.f) * 0.5f), FRotator(-FMath::RadiansToDegrees(WheelSpin[2]), 0.f, 0.f).Quaternion());
	for (int32 i = 0; i < 2; ++i)
	{
		PlaceLeaned(Headlights[i], Spec.SteerHead + SteerQ.RotateVector(FVector(22.f, (i == 0 ? -3.f : 3.f), -2.f)), SteerQ * FRotator(-6.f, 0.f, 0.f).Quaternion());
	}
	UpdateRiderPose(VisualSteerDeg);
}

void AIstanbulCar::UpdateRiderPose(float SteerDeg)
{
	AIstanbulCharacter* Character = Driver.Get();
	if (!Character || !Spec.bTwoWheeler)
	{
		return;
	}
	// Targets in the seat frame (origin at the rider's pelvis, X forward, Y right, Z up).
	const FVector Axle(Spec.FrontAxleX, 0.f, Spec.WheelRadius);
	const FVector Axis = (Spec.SteerHead - Axle).GetSafeNormal();
	FQuat SteerQ(Axis, FMath::DegreesToRadians(SteerDeg));
	if (SteerQ.RotateVector(FVector::ForwardVector).Y * SteerDeg < 0.f)
	{
		SteerQ = FQuat(Axis, -FMath::DegreesToRadians(SteerDeg));
	}
	auto GripAt = [&](float Side)
	{
		const FVector G(Spec.HandGrip.X, Side * FMath::Abs(Spec.HandGrip.Y), Spec.HandGrip.Z);
		return Spec.SteerHead + SteerQ.RotateVector(G - Spec.SteerHead) - Spec.Seat;
	};
	FIstanbulSeatedPose Pose;
	Pose.HandL = GripAt(-1.f) + FVector(-7.f, 0.f, 4.f);
	Pose.HandR = GripAt(1.f) + FVector(-7.f, 0.f, 4.f);
	Pose.FootL = FVector(Spec.Peg.X, -FMath::Abs(Spec.Peg.Y) + 4.f, Spec.Peg.Z) + FVector(-8.f, 0.f, 11.f) - Spec.Seat;
	Pose.FootR = FVector(Spec.Peg.X, FMath::Abs(Spec.Peg.Y) - 4.f, Spec.Peg.Z) + FVector(-8.f, 0.f, 11.f) - Spec.Seat;
	const float SpeedK = FMath::Clamp(GetSpeedKmh() / 120.f, 0.f, 1.f);
	Pose.TorsoLeanDeg = 16.f + 14.f * SpeedK;       // tuck in with speed
	Pose.HeadPitchDeg = -2.f;
	Pose.HeadYawDeg = FMath::Clamp(SteerDeg * 1.2f + LeanDeg * 0.3f, -35.f, 35.f); // look into the corner
	Pose.HeadRollDeg = -LeanDeg * 0.6f;              // keep the eyes level
	Pose.bHandsOnTargets = true;
	Pose.FingerCurl = 0.9f;
	Pose.FootPitchDeg = 12.f;
	Character->GetBody()->UpdateSeatedPose(Pose);
}

// ------------------------------------------------------------------ simulation

void AIstanbulCar::SetAIControlled(bool bAI, const FVector& ReleaseVelocity)
{
	if (bAIControlled == bAI)
	{
		return;
	}
	bAIControlled = bAI;
	Body->SetSimulatePhysics(!bAI);
	if (!bAI)
	{
		Body->SetPhysicsLinearVelocity(ReleaseVelocity);
		Body->WakeRigidBody();
	}
	bEngineRunning = bAI;
}

void AIstanbulCar::SetKinematicPose(const FVector& GroundLocation, const FRotator& Rotation, float Speed, float SteerDeg, float DeltaSeconds)
{
	const FQuat Q = Rotation.Quaternion();
	SetActorLocationAndRotation(GroundLocation + Q.GetUpVector() * Spec.BodyCenterZ, Q, false, nullptr, ETeleportType::None);
	KinematicSpeed = Speed;
	const FVector Ground(0.f, 0.f, -Spec.BodyCenterZ);
	for (int32 i = 0; i < 4; ++i)
	{
		const bool bFront = i < 2;
		const float Side = (i % 2 == 0) ? -1.f : 1.f;
		WheelSpin[i] += Speed / Spec.WheelRadius * DeltaSeconds;
		FRotator R(-FMath::RadiansToDegrees(WheelSpin[i]), (bFront ? SteerDeg : 0.f) + (Side > 0.f ? 180.f : 0.f), 0.f);
		if (Side > 0.f)
		{
			R.Pitch = -R.Pitch;
		}
		Wheels[i]->SetRelativeLocationAndRotation(Ground + FVector(bFront ? Spec.FrontAxleX : Spec.RearAxleX, Side * Spec.HalfTrack, Spec.WheelRadius), R);
	}
}

float AIstanbulCar::GetForwardSpeed() const
{
	if (bAIControlled)
	{
		return KinematicSpeed;
	}
	return FVector::DotProduct(Body->GetPhysicsLinearVelocity(), Body->GetForwardVector());
}

float AIstanbulCar::GetSpeedKmh() const
{
	if (bAIControlled)
	{
		return FMath::Abs(KinematicSpeed) / CarConst::KmhToCms;
	}
	return Body->GetPhysicsLinearVelocity().Size() / CarConst::KmhToCms;
}

void AIstanbulCar::SimulateWheels(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	const FTransform T = Body->GetComponentTransform();
	const FVector Up = T.GetUnitAxis(EAxis::Z);
	const FVector BodyForward = T.GetUnitAxis(EAxis::X);
	const float ForwardSpeed = GetForwardSpeed();
	const float SpeedKmh = FMath::Abs(ForwardSpeed) / CarConst::KmhToCms;

	// Spring and damper from the body's natural frequency, so every mass class rides sensibly.
	const float CornerMass = Spec.MassKg * 0.25f;
	const float Omega = 2.f * PI * Spec.SuspensionHz;
	const float SpringK = CornerMass * Omega * Omega;
	const float DamperC = 2.f * 0.5f * CornerMass * Omega;

	// Speed-sensitive steering: full lock when parking, a few degrees on the motorway.
	float SteerLimit = FMath::Lerp(Spec.MaxSteerDeg, 5.f, FMath::Clamp(SpeedKmh / 130.f, 0.f, 1.f));
	if (Spec.bTwoWheeler)
	{
		// A rider never turns the bar further than the tyres can hold: cap the steer angle at roughly 0.7 g of cornering for the current speed.
		const float V = FMath::Abs(SpeedKmh) / 3.6f;
		const float Wheelbase = (Spec.FrontAxleX - Spec.RearAxleX) / 100.f;
		SteerLimit = FMath::Min(SteerLimit, FMath::Max(1.2f, FMath::RadiansToDegrees(FMath::Atan(7.f * Wheelbase / FMath::Max(V * V, 1.f)))));
	}
	Steer = FMath::FInterpTo(Steer, SteerInput, DeltaSeconds, SteerInput == 0.f ? 6.f : 4.f);
	const float SteerDeg = Steer * SteerLimit;

	// Pedals. Throttle against the direction of travel brakes first; from standstill it selects reverse.
	float Drive = 0.f, Brake = 0.f;
	if (bEngineRunning)
	{
		if (ThrottleInput > 0.f)
		{
			if (ForwardSpeed < -60.f) { Brake = ThrottleInput; } else { Drive = ThrottleInput; }
		}
		else if (ThrottleInput < 0.f)
		{
			if (ForwardSpeed > 60.f) { Brake = -ThrottleInput; } else { Drive = ThrottleInput * 0.45f; }
		}
	}
	else if (ThrottleInput != 0.f)
	{
		Brake = FMath::Abs(ThrottleInput);
	}
	if (!Driver.IsValid() && ThrottleInput == 0.f && !bEngineRunning)
	{
		Brake = 1.f; // parked: in gear, handbrake on
	}

	// Power-limited drive force (N), then converted to kg*cm/s^2.
	const float SpeedMs = FMath::Max(FMath::Abs(ForwardSpeed) * 0.01f, 0.5f);
	float DriveForceN = FMath::Min(Spec.PeakForceN, Spec.PowerKW * 1000.f / SpeedMs) * Drive;
	if (SpeedKmh > Spec.TopSpeedKmh || (Drive < 0.f && SpeedKmh > 35.f))
	{
		DriveForceN = 0.f;
	}
	const int32 DrivenWheels = Spec.Drive == ECarDrive::All ? 4 : 2;
	const float MaxBrakeN = Spec.MassKg * 9.8f * 1.05f;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(CarWheel), false, this);
	if (Driver.IsValid())
	{
		Params.AddIgnoredActor(Driver.Get());
	}
	const FVector Ground(0.f, 0.f, -Spec.BodyCenterZ);
	WheelsOnGround = 0;

	for (int32 i = 0; i < 4; ++i)
	{
		const bool bFront = i < 2;
		const float Side = (i % 2 == 0) ? -1.f : 1.f;
		const FVector Local = Ground + FVector(bFront ? Spec.FrontAxleX : Spec.RearAxleX, Side * Spec.HalfTrack, Spec.WheelRadius + CarConst::RestLength);
		const FVector Top = T.TransformPosition(Local);
		const float MaxLength = CarConst::RestLength + CarConst::SuspensionTravel;
		const float MinLength = CarConst::RestLength - CarConst::SuspensionTravel;

		FHitResult Hit;
		const bool bHit = World->LineTraceSingleByChannel(Hit, Top, Top - Up * (MaxLength + Spec.WheelRadius), ECC_Visibility, Params);
		float Length = MaxLength;
		if (bHit)
		{
			Length = FMath::Clamp(Hit.Distance - Spec.WheelRadius, MinLength, MaxLength);
			++WheelsOnGround;

			const FVector PointVelocity = Body->GetPhysicsLinearVelocityAtPoint(Hit.ImpactPoint);
			const FVector Normal = Hit.ImpactNormal;
			const float Compression = CarConst::RestLength + CornerMass * 980.f / SpringK - Length;
			const float CompressSpeed = (SuspensionLength[i] - Length) / FMath::Max(DeltaSeconds, 1e-3f);
			float Load = SpringK * Compression + DamperC * FMath::Clamp(CompressSpeed, -400.f, 400.f);
			if (Hit.Distance - Spec.WheelRadius < MinLength)
			{
				Load += SpringK * 6.f * (MinLength - (Hit.Distance - Spec.WheelRadius)); // bump stop
			}
			Load = FMath::Clamp(Load, 0.f, CornerMass * 980.f * 5.f);
			Body->AddForceAtLocation(Normal * Load, Top);

			// Tyre frame on the ground plane.
			const FQuat SteerQuat(Up, FMath::DegreesToRadians(bFront ? SteerDeg : 0.f));
			FVector WheelForward = FVector::VectorPlaneProject(SteerQuat.RotateVector(BodyForward), Normal).GetSafeNormal();
			const FVector WheelRight = FVector::CrossProduct(Normal, WheelForward);
			const float LongSpeed = FVector::DotProduct(PointVelocity, WheelForward);
			const float LatSpeed = FVector::DotProduct(PointVelocity, WheelRight);

			const bool bDriven = Spec.Drive == ECarDrive::All || (Spec.Drive == ECarDrive::Front) == bFront;
			float LongForce = bDriven ? DriveForceN * 100.f / DrivenWheels : 0.f;
			// Brakes: 60/40 bias, never more than what stops the wheel within this step (also acts as ABS).
			float BrakeForce = Brake * MaxBrakeN * 100.f * (bFront ? 0.30f : 0.20f);
			float Mu = 1.05f * Spec.Grip;
			if (bHandbrake && !bFront)
			{
				BrakeForce = MaxBrakeN * 100.f * 0.3f;
				Mu *= 0.55f; // locked rears slide
			}
			const float StopForce = FMath::Abs(LongSpeed) * CornerMass / FMath::Max(DeltaSeconds, 1e-3f);
			LongForce -= FMath::Sign(LongSpeed) * FMath::Min(BrakeForce, StopForce);
			LongForce -= LongSpeed * CornerMass * 0.012f * 9.8f * 0.1f; // rolling resistance

			float LatForce = -LatSpeed * CornerMass / FMath::Max(DeltaSeconds, 1e-3f) * 0.42f;

			// Friction circle.
			const float Limit = Mu * Load;
			const float Total = FMath::Sqrt(LongForce * LongForce + LatForce * LatForce);
			if (Total > Limit && Total > KINDA_SMALL_NUMBER)
			{
				const float Scale = Limit / Total;
				LongForce *= Scale;
				LatForce *= Scale;
			}
			// Apply a little above the contact patch: keeps body roll and pitch believable without an anti-roll bar model.
			const FVector ForcePoint = Hit.ImpactPoint + Up * (Spec.WheelRadius + 12.f);
			Body->AddForceAtLocation(WheelForward * LongForce + WheelRight * LatForce, ForcePoint);

			WheelSpin[i] += (bHandbrake && !bFront ? 0.f : LongSpeed) / Spec.WheelRadius * DeltaSeconds;
		}
		else
		{
			WheelSpin[i] += ForwardSpeed / Spec.WheelRadius * DeltaSeconds * 0.98f;
		}
		SuspensionLength[i] = Length;
		if (Spec.bTwoWheeler)
		{
			continue; // wheel meshes are placed together with the lean in UpdateTwoWheelerVisuals
		}

		const FVector WheelLocal = Local - FVector(0.f, 0.f, Length);
		const FRotator WheelRot(-FMath::RadiansToDegrees(WheelSpin[i]), (bFront ? SteerDeg : 0.f) + (Side > 0.f ? 180.f : 0.f), 0.f);
		FRotator Final = WheelRot;
		if (Side > 0.f)
		{
			Final.Pitch = -Final.Pitch;
		}
		Wheels[i]->SetRelativeLocationAndRotation(WheelLocal, Final);
	}

	if (Spec.bTwoWheeler)
	{
		// Balance: a rider keeps the bike upright (about its roll axis only; pitch stays free so it follows slopes and can wheelie a little).
		const FVector WorldUp = FVector::UpVector;
		const FVector TargetUp = (WorldUp - BodyForward * FVector::DotProduct(WorldUp, BodyForward)).GetSafeNormal();
		const FVector Spin = Body->GetPhysicsAngularVelocityInRadians();
		const FVector RollAccel = FVector::CrossProduct(Up, TargetUp) * 150.f - BodyForward * FVector::DotProduct(Spin, BodyForward) * 20.f;
		Body->AddTorqueInRadians(RollAccel, NAME_None, true);
		for (int32 i = 0; i < 4; i += 2)
		{
			WheelSpin[i + 1] = WheelSpin[i];
		}
		UpdateTwoWheelerVisuals(SteerDeg, DeltaSeconds);
	}

	// Aerodynamic drag and a touch of downforce.
	const FVector Velocity = Body->GetPhysicsLinearVelocity();
	const float V = Velocity.Size();
	if (V > 10.f)
	{
		const float DragN = 0.5f * 1.2f * 0.32f * (Spec.BodyExtent.Y * Spec.BodyExtent.Z * 4.f * 1e-4f) * FMath::Square(V * 0.01f);
		Body->AddForce(-Velocity / V * DragN * 100.f);
	}

	// Gear and rpm for the dashboard and (later) the engine sound.
	static const float GearTop[6] = { 38.f, 68.f, 102.f, 140.f, 185.f, 400.f };
	if (ForwardSpeed < -30.f)
	{
		Gear = -1;
		RPM = FMath::FInterpTo(RPM, 900.f + SpeedKmh * 90.f, DeltaSeconds, 6.f);
	}
	else
	{
		int32 G = 0;
		while (G < 5 && SpeedKmh > GearTop[G] * (Spec.TopSpeedKmh / 185.f))
		{
			++G;
		}
		Gear = G + 1;
		const float Lo = G == 0 ? 0.f : GearTop[G - 1] * (Spec.TopSpeedKmh / 185.f);
		const float Hi = GearTop[G] * (Spec.TopSpeedKmh / 185.f);
		const float Target = bEngineRunning ? FMath::Lerp(G == 0 ? 850.f : 2400.f, 6200.f, FMath::Clamp((SpeedKmh - Lo) / (Hi - Lo), 0.f, 1.f)) + FMath::Abs(Drive) * 300.f : 0.f;
		RPM = FMath::FInterpTo(RPM, Target, DeltaSeconds, 5.f);
	}
}

void AIstanbulCar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (FPlatformTime::Seconds() - LastLookTime > 2.0)
	{
		LookOffset = FMath::RInterpTo(LookOffset, FRotator::ZeroRotator, DeltaSeconds, 2.f);
	}
	const bool bChase = CameraMode == ECarCameraMode::CloseChase || CameraMode == ECarCameraMode::FarChase;
	CameraBoom->SetRelativeRotation(FRotator((bChase ? -10.f : 0.f) + LookOffset.Pitch, LookOffset.Yaw + (bLookBehind ? 180.f : 0.f), 0.f));
	if (bChase)
	{
		// Pull the camera back a little and widen the view with speed.
		const float K = FMath::Clamp(GetSpeedKmh() / 140.f, 0.f, 1.f);
		Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, 82.f + 10.f * K, DeltaSeconds, 3.f));
	}

	UpdateEngineAudio();
	if (bAIControlled || !Body->IsSimulatingPhysics())
	{
		return;
	}
	if (!Driver.IsValid() && !bEngineRunning && !Body->RigidBodyIsAwake())
	{
		return; // parked and asleep
	}
	SimulateWheels(FMath::Min(DeltaSeconds, 1.f / 30.f));
}

void AIstanbulCar::SetEngineRunning(bool bRunning)
{
	if (bEngineRunning != bRunning)
	{
		bEngineRunning = bRunning;
		Body->WakeRigidBody();
		UE_LOG(LogIstanbul, Log, TEXT("%s engine %s"), *GetName(), bEngineRunning ? TEXT("started") : TEXT("stopped"));
	}
}

void AIstanbulCar::SetHeadlights(bool bOn)
{
	bHeadlights = bOn;
	for (USpotLightComponent* Light : Headlights)
	{
		Light->SetVisibility(bOn);
	}
}

void AIstanbulCar::ResetTransform(const FVector& Location, const FRotator& Rotation)
{
	Body->SetWorldLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::ResetPhysics);
	Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
	Body->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
	Body->WakeRigidBody();
}

// ------------------------------------------------------------------ entering and leaving

FText AIstanbulCar::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	switch (CarType)
	{
	case EIstanbulCarType::Taxi: return LOCTEXT("EnterTaxi", "Taksiye bin");
	case EIstanbulCarType::Van: return LOCTEXT("EnterVan", "Minibüse bin");
	case EIstanbulCarType::Bus: return LOCTEXT("EnterBus", "Otobüse bin");
	case EIstanbulCarType::Motorcycle: return LOCTEXT("EnterMoto", "Motosiklete bin");
	default: return LOCTEXT("EnterCar", "Arabaya bin");
	}
}

bool AIstanbulCar::CanInteract_Implementation(AActor* Interactor) const
{
	const AIstanbulCharacter* Character = Cast<AIstanbulCharacter>(Interactor);
	return Character && !Driver.IsValid() && !Character->GetCurrentVehicle() && GetSpeedKmh() < 8.f;
}

void AIstanbulCar::Interact_Implementation(AActor* Interactor)
{
	AIstanbulCharacter* Character = Cast<AIstanbulCharacter>(Interactor);
	APlayerController* PC = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	if (!PC || Driver.IsValid())
	{
		return;
	}
	if (bAIControlled)
	{
		if (UTrafficWorldSubsystem* Traffic = GetWorld()->GetSubsystem<UTrafficWorldSubsystem>())
		{
			Traffic->ReleaseCar(this);
		}
		SetAIControlled(false);
	}
	Driver = Character;
	Character->EnterVehicleSeat(DriverSeat);
	if (Spec.bTwoWheeler)
	{
		Character->GetBody()->BeginSeatedPose(); // the rider stays visible: legs on the pegs, hands on the bars
		UpdateRiderPose(0.f);
	}
	else
	{
		Character->GetBody()->SetBodyHidden(true); // no car interior yet: the driver is hidden behind the glass
	}
	ApplyCameraMode();
	PC->Possess(this);
	PC->SetViewTarget(Character);
	PC->SetViewTargetWithBlend(this, 0.5f, VTBlend_EaseInOut, 2.f);
	if (bStartEngineOnEnter)
	{
		SetEngineRunning(true);
	}
	Body->WakeRigidBody();
	UE_LOG(LogIstanbul, Log, TEXT("%s entered %s"), *Character->GetName(), *GetName());
}

bool AIstanbulCar::FindExit(FVector& OutLocation) const
{
	const AIstanbulCharacter* Character = Driver.Get();
	const float Radius = Character ? Character->GetCapsuleComponent()->GetScaledCapsuleRadius() : 35.f;
	const float HalfHeight = Character ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CarExit), false, this);
	if (Character)
	{
		Params.AddIgnoredActor(Character);
	}
	const FTransform T = Body->GetComponentTransform();
	const FVector Right = FVector(T.GetUnitAxis(EAxis::Y).X, T.GetUnitAxis(EAxis::Y).Y, 0.f).GetSafeNormal();
	const FVector Forward = FVector(T.GetUnitAxis(EAxis::X).X, T.GetUnitAxis(EAxis::X).Y, 0.f).GetSafeNormal();
	const float SideDist = Spec.BodyExtent.Y + Radius + 35.f;
	const float SeatX = Spec.Seat.X;
	// Driver's door first, then the passenger side, then further along the car, then behind and in front.
	const FVector Candidates[] = {
		Forward * SeatX - Right * SideDist, Forward * SeatX + Right * SideDist,
		Forward * (SeatX - 110.f) - Right * SideDist, Forward * (SeatX - 110.f) + Right * SideDist,
		Forward * (SeatX + 110.f) - Right * SideDist, Forward * (SeatX + 110.f) + Right * SideDist,
		-Forward * (Spec.BodyExtent.X + Radius + 50.f), Forward * (Spec.BodyExtent.X + Radius + 50.f) };
	for (const FVector& Offset : Candidates)
	{
		const FVector Base = T.GetLocation() + Offset;
		FHitResult Floor;
		if (!World->LineTraceSingleByChannel(Floor, Base + FVector(0, 0, 120.f), Base - FVector(0, 0, 320.f), ECC_Visibility, Params) || Floor.ImpactNormal.Z < 0.6f)
		{
			continue;
		}
		const FVector Spot = Floor.ImpactPoint + FVector(0, 0, HalfHeight + 4.f);
		if (World->OverlapBlockingTestByChannel(Spot, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, HalfHeight), Params))
		{
			continue;
		}
		// Nothing between the seat and the spot (wall, another car).
		FHitResult Block;
		if (World->LineTraceSingleByChannel(Block, T.GetLocation() + FVector(0, 0, 20.f), Spot, ECC_Visibility, Params))
		{
			continue;
		}
		OutLocation = Spot;
		return true;
	}
	return false;
}

bool AIstanbulCar::RequestExit(bool bDockOnly)
{
	AIstanbulCharacter* Character = Driver.Get();
	if (!Character || bDockOnly || GetSpeedKmh() > 12.f)
	{
		return false;
	}
	FVector ExitLocation;
	if (!FindExit(ExitLocation))
	{
		UE_LOG(LogIstanbul, Log, TEXT("%s: no free place to get out"), *GetName());
		return false;
	}
	AController* OwningController = GetController();
	ThrottleInput = 0.f;
	SteerInput = 0.f;
	bHandbrake = false;
	bLookBehind = false;
	Driver.Reset();
	SetEngineRunning(false);

	Character->GetBody()->EndSeatedPose();
	Character->GetBody()->SetBodyHidden(false);
	Character->ExitVehicleAt(ExitLocation, GetActorRotation());
	if (OwningController)
	{
		OwningController->Possess(Character);
		if (APlayerController* PC = Cast<APlayerController>(OwningController))
		{
			PC->SetControlRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
			PC->SetViewTarget(this);
			PC->SetViewTargetWithBlend(Character, 0.45f, VTBlend_EaseInOut, 2.f);
		}
	}
	UE_LOG(LogIstanbul, Log, TEXT("%s left %s at %s"), *Character->GetName(), *GetName(), *ExitLocation.ToCompactString());
	return true;
}

// ------------------------------------------------------------------ camera and input

void AIstanbulCar::ApplyCameraMode()
{
	const FVector Ground(0.f, 0.f, -Spec.BodyCenterZ);
	const float Size = FMath::Max(Spec.BodyExtent.X / 200.f, 0.78f);
	switch (CameraMode)
	{
	case ECarCameraMode::FarChase:
		CameraBoom->SetRelativeLocation(Ground + FVector(0.f, 0.f, Spec.BodyExtent.Z * 2.f + 70.f));
		CameraBoom->TargetArmLength = 820.f * Size;
		CameraBoom->bEnableCameraLag = true;
		break;
	case ECarCameraMode::Driver:
		CameraBoom->SetRelativeLocation(Ground + Spec.Seat + (Spec.bTwoWheeler ? FVector(34.f, 0.f, 72.f) : FVector(8.f, 0.f, 58.f)));
		CameraBoom->TargetArmLength = 0.f;
		CameraBoom->bEnableCameraLag = false;
		break;
	case ECarCameraMode::Hood:
		CameraBoom->SetRelativeLocation(Ground + FVector(Spec.FrontAxleX - 20.f, 0.f, Spec.WheelRadius + 95.f));
		CameraBoom->TargetArmLength = 0.f;
		CameraBoom->bEnableCameraLag = false;
		break;
	default:
		CameraBoom->SetRelativeLocation(Ground + FVector(0.f, 0.f, Spec.BodyExtent.Z * 2.f + 45.f));
		CameraBoom->TargetArmLength = 520.f * Size;
		CameraBoom->bEnableCameraLag = true;
		break;
	}
	CameraBoom->bDoCollisionTest = CameraBoom->TargetArmLength > 0.f;
	BodyMesh->SetOwnerNoSee(false);
}

void AIstanbulCar::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	UInputMappingContext* Context = MappingContext.LoadSynchronous();
	if (!Context)
	{
		UE_LOG(LogIstanbul, Error, TEXT("Car mapping context missing: %s"), *MappingContext.ToString());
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

void AIstanbulCar::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		return;
	}
	auto Bind = [this, Input](FName Key, ETriggerEvent Event, void (AIstanbulCar::*Func)(const FInputActionValue&))
	{
		const TSoftObjectPtr<UInputAction>* Soft = Actions.Find(Key);
		if (UInputAction* Action = Soft ? Soft->LoadSynchronous() : nullptr)
		{
			Input->BindAction(Action, Event, this, Func);
		}
		else
		{
			UE_LOG(LogIstanbul, Error, TEXT("Car input action missing: %s"), *Key.ToString());
		}
	};
	Bind(TEXT("Throttle"), ETriggerEvent::Triggered, &AIstanbulCar::ThrottleTriggered);
	Bind(TEXT("Throttle"), ETriggerEvent::Completed, &AIstanbulCar::ThrottleCompleted);
	Bind(TEXT("Steer"), ETriggerEvent::Triggered, &AIstanbulCar::SteerTriggered);
	Bind(TEXT("Steer"), ETriggerEvent::Completed, &AIstanbulCar::SteerCompleted);
	Bind(TEXT("Handbrake"), ETriggerEvent::Started, &AIstanbulCar::HandbrakeStarted);
	Bind(TEXT("Handbrake"), ETriggerEvent::Completed, &AIstanbulCar::HandbrakeCompleted);
	Bind(TEXT("Exit"), ETriggerEvent::Started, &AIstanbulCar::ExitPressed);
	Bind(TEXT("Camera"), ETriggerEvent::Started, &AIstanbulCar::CameraPressed);
	Bind(TEXT("Look"), ETriggerEvent::Triggered, &AIstanbulCar::LookTriggered);
	Bind(TEXT("Horn"), ETriggerEvent::Started, &AIstanbulCar::HornPressed);
	Bind(TEXT("Lights"), ETriggerEvent::Started, &AIstanbulCar::LightsPressed);
	Bind(TEXT("Engine"), ETriggerEvent::Started, &AIstanbulCar::EnginePressed);
	Bind(TEXT("LookBehind"), ETriggerEvent::Started, &AIstanbulCar::LookBehindStarted);
	Bind(TEXT("LookBehind"), ETriggerEvent::Completed, &AIstanbulCar::LookBehindCompleted);
}

void AIstanbulCar::ThrottleTriggered(const FInputActionValue& Value) { SetThrottleInput(Value.Get<float>()); }
void AIstanbulCar::ThrottleCompleted(const FInputActionValue&) { SetThrottleInput(0.f); }
void AIstanbulCar::SteerTriggered(const FInputActionValue& Value) { SetSteerInput(Value.Get<float>()); }
void AIstanbulCar::SteerCompleted(const FInputActionValue&) { SetSteerInput(0.f); }
void AIstanbulCar::HandbrakeStarted(const FInputActionValue&) { bHandbrake = true; }
void AIstanbulCar::HandbrakeCompleted(const FInputActionValue&) { bHandbrake = false; }
void AIstanbulCar::ExitPressed(const FInputActionValue&) { RequestExit(false); }
void AIstanbulCar::EnginePressed(const FInputActionValue&) { SetEngineRunning(!bEngineRunning); }
void AIstanbulCar::LightsPressed(const FInputActionValue&) { SetHeadlights(!bHeadlights); }
void AIstanbulCar::LookBehindStarted(const FInputActionValue&) { bLookBehind = true; }
void AIstanbulCar::LookBehindCompleted(const FInputActionValue&) { bLookBehind = false; }

void AIstanbulCar::CameraPressed(const FInputActionValue&)
{
	CameraMode = static_cast<ECarCameraMode>((static_cast<uint8>(CameraMode) + 1) % 4);
	ApplyCameraMode();
}

void AIstanbulCar::LookTriggered(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	LookOffset.Yaw = FRotator::NormalizeAxis(LookOffset.Yaw + Axis.X);
	LookOffset.Pitch = FMath::Clamp(LookOffset.Pitch + Axis.Y, -35.f, 30.f);
	LastLookTime = FPlatformTime::Seconds();
}

void AIstanbulCar::HornPressed(const FInputActionValue&)
{
	Honk();
}

void AIstanbulCar::Honk()
{
	const double Now = FPlatformTime::Seconds();
	if (Now - LastHorn < 0.35)
	{
		return;
	}
	LastHorn = Now;
	if (USoundBase* Sound = UIstanbulAudioSubsystem::LoadSound(Spec.bTwoWheeler ? TEXT("SFX_HornMoto") : TEXT("SFX_HornCar")))
	{
		const float Pitch = CarType == EIstanbulCarType::Bus ? 0.72f : CarType == EIstanbulCarType::Van ? 0.88f : 1.f;
		UGameplayStatics::SpawnSoundAttached(Sound, Body, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true, 0.8f, Pitch, 0.f, UIstanbulAudioSubsystem::GetStreetAttenuation());
	}
	UE_LOG(LogIstanbul, Verbose, TEXT("%s: horn"), *GetName());
}

void AIstanbulCar::UpdateEngineAudio()
{
	if (!EngineAudio->Sound)
	{
		return;
	}
	bool bAudible = bEngineRunning;
	if (bAudible && !Driver.IsValid())
	{
		// Traffic: only cars close to the listener get a voice.
		const APlayerController* PC = GetWorld()->GetFirstPlayerController();
		bAudible = PC && PC->PlayerCameraManager && FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation()) < FMath::Square(4200.f);
	}
	if (!bAudible)
	{
		if (EngineAudio->IsPlaying())
		{
			EngineAudio->FadeOut(0.25f, 0.f);
		}
		return;
	}
	if (!EngineAudio->IsPlaying())
	{
		EngineAudio->FadeIn(0.2f, 1.f);
	}
	float Pitch, Volume;
	if (bAIControlled)
	{
		const float Kmh = FMath::Abs(KinematicSpeed) / CarConst::KmhToCms;
		Pitch = 0.62f + 0.5f * FMath::Frac(Kmh / 38.f) + Kmh / 260.f; // rises and drops back as if changing gear
		Volume = 0.30f;
	}
	else
	{
		Pitch = 0.55f + 1.45f * FMath::Clamp(RPM / 6500.f, 0.f, 1.f);
		Volume = 0.26f + 0.34f * FMath::Abs(ThrottleInput);
	}
	if (CarType == EIstanbulCarType::Bus || CarType == EIstanbulCarType::Van)
	{
		Pitch *= 0.72f;
	}
	EngineAudio->SetPitchMultiplier(Pitch);
	EngineAudio->SetVolumeMultiplier(Volume);
}

void AIstanbulCar::OnBodyHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	// Impulse is in kg*cm/s: divide by mass for the speed change of this body.
	const float DeltaV = NormalImpulse.Size() / FMath::Max(Spec.MassKg, 1.f);
	const double Now = FPlatformTime::Seconds();
	if (DeltaV > 90.f && Now - LastImpactSound > 0.25)
	{
		LastImpactSound = Now;
		UIstanbulAudioSubsystem::PlayAt(this, TEXT("SFX_Impact"), Hit.ImpactPoint, FMath::Clamp(DeltaV / 700.f, 0.25f, 1.f), FMath::FRandRange(0.8f, 1.15f));
	}
}

#undef LOCTEXT_NAMESPACE
