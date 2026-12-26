// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Interaction/IstanbulInteractable.h"
#include "Vehicles/IstanbulVehicle.h"
#include "IstanbulCar.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class USpotLightComponent;
class UInputAction;
class UInputMappingContext;
class AIstanbulCharacter;
class UMaterialInstanceDynamic;
class UAudioComponent;
struct FInputActionValue;

UENUM(BlueprintType)
enum class EIstanbulCarType : uint8
{
	Hatchback,
	Sedan,
	Taxi,
	SUV,
	Van,
	Bus,
	Motorcycle
};

UENUM(BlueprintType)
enum class ECarDrive : uint8
{
	Front,
	Rear,
	All
};

UENUM(BlueprintType)
enum class ECarCameraMode : uint8
{
	CloseChase,
	FarChase,
	Driver,
	Hood
};

/** Handling and dimensions of one car type. Distances in cm, mass in kg, power in kW. */
USTRUCT(BlueprintType)
struct FIstanbulCarSpec
{
	GENERATED_BODY()

	FName MeshName;
	FVector BodyExtent = FVector(200.f, 85.f, 50.f);
	float BodyCenterZ = 85.f;
	float FrontAxleX = 130.f;
	float RearAxleX = -130.f;
	float HalfTrack = 73.f;
	float WheelRadius = 31.f;
	FVector Seat = FVector(20.f, -36.f, 62.f);
	float MassKg = 1200.f;
	float PowerKW = 70.f;
	float PeakForceN = 5200.f;
	float TopSpeedKmh = 175.f;
	float Grip = 1.0f;
	float SuspensionHz = 1.6f;
	float MaxSteerDeg = 36.f;
	ECarDrive Drive = ECarDrive::Front;
	/** Two-wheeler: the rider stays visible, the body leans into corners and a balance controller keeps it upright. */
	bool bTwoWheeler = false;
	/** Motorcycle only, relative to the ground point under the centre: steering head, hand grips (left), foot pegs (left). */
	FVector SteerHead = FVector::ZeroVector;
	FVector HandGrip = FVector::ZeroVector;
	FVector Peg = FVector::ZeroVector;
};

/**
 * Drivable car with a custom raycast-wheel model on a Chaos rigid body: four suspension rays (spring + damper), tyre forces limited by a
 * friction circle, power-limited drive force, brakes with a simple ABS, handbrake, speed-sensitive steering and aerodynamic drag.
 * The body and wheels are the project's own procedural meshes (Tools/City/vehicles.py). Each EIstanbulCarType has its own personality.
 */
UCLASS()
class ISTANBULLIVINGCITY_API AIstanbulCar : public APawn, public IIstanbulInteractable, public IIstanbulVehicle
{
	GENERATED_BODY()

public:
	AIstanbulCar();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;

	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;

	virtual bool RequestExit(bool bDockOnly) override;
	virtual bool HasDriver() const override { return Driver.IsValid(); }

	static FIstanbulCarSpec MakeSpec(EIstanbulCarType Type);

	UFUNCTION(BlueprintCallable, Category = "Istanbul|Car")
	void SetCarType(EIstanbulCarType NewType);

	UFUNCTION(BlueprintCallable, Category = "Istanbul|Car")
	void SetPaint(FLinearColor Color);

	UFUNCTION(BlueprintCallable, Category = "Istanbul|Car")
	void SetEngineRunning(bool bRunning);

	UFUNCTION(BlueprintPure, Category = "Istanbul|Car")
	bool IsEngineRunning() const { return bEngineRunning; }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Car")
	float GetSpeedKmh() const;

	/** Signed speed along the car's forward axis, cm/s. */
	UFUNCTION(BlueprintPure, Category = "Istanbul|Car")
	float GetForwardSpeed() const;

	UFUNCTION(BlueprintPure, Category = "Istanbul|Car")
	int32 GetGear() const { return Gear; }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Car")
	float GetRPM() const { return RPM; }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Car")
	bool AreHeadlightsOn() const { return bHeadlights; }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Car")
	int32 GetWheelsOnGround() const { return WheelsOnGround; }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Car")
	AIstanbulCharacter* GetDriver() const { return Driver.Get(); }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Car")
	bool IsMotorcycle() const { return Spec.bTwoWheeler; }

	/** Visual lean into the corner, degrees, positive to the right (motorcycle only). */
	UFUNCTION(BlueprintPure, Category = "Istanbul|Car")
	float GetLeanDeg() const { return LeanDeg; }

	UFUNCTION(BlueprintCallable, Category = "Istanbul|Car")
	void Honk();

	UFUNCTION(BlueprintCallable, Category = "Istanbul|Car")
	void ResetTransform(const FVector& Location, const FRotator& Rotation);

	/** Direct control (player input, tests, AI). Throttle > 0 accelerates forward; < 0 brakes, then reverses. */
	void SetThrottleInput(float Value) { ThrottleInput = FMath::Clamp(Value, -1.f, 1.f); }
	void SetSteerInput(float Value) { SteerInput = FMath::Clamp(Value, -1.f, 1.f); }
	void SetHandbrake(bool bOn) { bHandbrake = bOn; }
	void SetHeadlights(bool bOn);

	/** Traffic mode: no rigid-body simulation, the traffic system places the car every frame. Entering such a car hands it to the player. */
	void SetAIControlled(bool bAI, const FVector& ReleaseVelocity = FVector::ZeroVector);
	bool IsAIControlled() const { return bAIControlled; }
	void SetKinematicPose(const FVector& GroundLocation, const FRotator& Rotation, float Speed, float SteerDeg, float DeltaSeconds);

	UBoxComponent* GetBody() const { return Body; }
	const FIstanbulCarSpec& GetSpec() const { return Spec; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Istanbul|Car")
	EIstanbulCarType CarType = EIstanbulCarType::Hatchback;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Istanbul|Car")
	FLinearColor Paint = FLinearColor(0.55f, 0.06f, 0.05f);

	/** Parked cars start with the engine off and sleep until touched. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Istanbul|Car")
	bool bStartEngineOnEnter = true;

protected:
	void ThrottleTriggered(const FInputActionValue& Value);
	void ThrottleCompleted(const FInputActionValue& Value);
	void SteerTriggered(const FInputActionValue& Value);
	void SteerCompleted(const FInputActionValue& Value);
	void HandbrakeStarted(const FInputActionValue& Value);
	void HandbrakeCompleted(const FInputActionValue& Value);
	void ExitPressed(const FInputActionValue& Value);
	void CameraPressed(const FInputActionValue& Value);
	void LookTriggered(const FInputActionValue& Value);
	void HornPressed(const FInputActionValue& Value);
	void LightsPressed(const FInputActionValue& Value);
	void EnginePressed(const FInputActionValue& Value);
	void LookBehindStarted(const FInputActionValue& Value);
	void LookBehindCompleted(const FInputActionValue& Value);

	void ApplySpec();
	void ApplyCameraMode();
	void SimulateWheels(float DeltaSeconds);
	void UpdateEngineAudio();
	void UpdateTwoWheelerVisuals(float SteerDeg, float DeltaSeconds);
	void UpdateRiderPose(float SteerDeg);
	/** Rotation about the ground line under the car by the current lean: used for everything visual on a two-wheeler. */
	void PlaceLeaned(USceneComponent* Comp, const FVector& LocalFromGround, const FQuat& LocalRotation) const;

	UFUNCTION()
	void OnBodyHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);
	bool FindExit(FVector& OutLocation) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Car")
	TObjectPtr<UBoxComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<UStaticMeshComponent> Wheels[4];

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<UStaticMeshComponent> Fork;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<UAudioComponent> EngineAudio;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<USceneComponent> DriverSeat;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<USpotLightComponent> Headlights[2];

	UPROPERTY(EditAnywhere, Category = "Istanbul|Input")
	TSoftObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(EditAnywhere, Category = "Istanbul|Input")
	TMap<FName, TSoftObjectPtr<UInputAction>> Actions;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PaintMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ForkPaintMID;

private:
	FIstanbulCarSpec Spec;
	TWeakObjectPtr<AIstanbulCharacter> Driver;
	bool bAIControlled = false;
	float KinematicSpeed = 0.f;
	bool bEngineRunning = false;
	bool bHandbrake = false;
	bool bHeadlights = false;
	bool bLookBehind = false;
	float ThrottleInput = 0.f;
	float SteerInput = 0.f;
	float Steer = 0.f;
	float WheelSpin[4] = { 0.f, 0.f, 0.f, 0.f };
	float SuspensionLength[4] = { 0.f, 0.f, 0.f, 0.f };
	int32 WheelsOnGround = 0;
	int32 Gear = 1;
	float RPM = 800.f;
	FRotator LookOffset = FRotator::ZeroRotator;
	double LastLookTime = 0.0;
	ECarCameraMode CameraMode = ECarCameraMode::CloseChase;
	float LeanDeg = 0.f;
	float LastYawDeg = 0.f;
	float YawRateDeg = 0.f;
	float VisualSteerDeg = 0.f;
	double LastImpactSound = 0.0;
	double LastHorn = 0.0;
};
