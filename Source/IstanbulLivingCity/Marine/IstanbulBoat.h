// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Interaction/IstanbulInteractable.h"
#include "Vehicles/IstanbulVehicle.h"
#include "IstanbulBoat.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UPointLightComponent;
class UBuoyancyPhysicsComponent;
class UInputAction;
class UInputMappingContext;
class AIstanbulCharacter;
struct FInputActionValue;

UENUM(BlueprintType)
enum class EBoatCameraMode : uint8
{
	CloseChase,
	FarChase,
	Helm
};

/**
 * Small controllable motorboat (placeholder hull from engine shapes).
 * Physics: simulated box body + UBuoyancyPhysicsComponent (multi-point buoyancy, damping, drag),
 * propeller thrust applied at the stern below the waterline only while it is submerged,
 * rudder yaw torque that scales with forward speed (plus a little prop-wash steering).
 * Throttle is a lever: W/S move it, Space sets neutral. Engine must be started (R).
 */
UCLASS()
class ISTANBULLIVINGCITY_API AIstanbulBoat : public APawn, public IIstanbulInteractable, public IIstanbulVehicle
{
	GENERATED_BODY()

public:
	AIstanbulBoat();

	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;

	// IIstanbulInteractable
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;

	// IIstanbulVehicle
	virtual bool RequestExit(bool bDockOnly) override;
	virtual bool HasDriver() const override { return Driver.IsValid(); }

	UFUNCTION(BlueprintCallable, Category = "Istanbul|Boat")
	void SetEngineRunning(bool bRunning);

	UFUNCTION(BlueprintCallable, Category = "Istanbul|Boat")
	void ToggleEngine() { SetEngineRunning(!bEngineRunning); }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Boat")
	bool IsEngineRunning() const { return bEngineRunning; }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Boat")
	float GetThrottleLever() const { return ThrottleLever; }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Boat")
	float GetSpeedKnots() const;

	UFUNCTION(BlueprintPure, Category = "Istanbul|Boat")
	bool AreNavLightsOn() const { return bNavLightsOn; }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Boat")
	EBoatCameraMode GetCameraMode() const { return CameraMode; }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Boat")
	AIstanbulCharacter* GetDriver() const { return Driver.Get(); }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Boat")
	float GetSubmergedFraction() const;

	/** Teleports the hull and clears its velocity (tests, respawn). */
	UFUNCTION(BlueprintCallable, Category = "Istanbul|Boat")
	void ResetTransform(const FVector& Location, const FRotator& Rotation);

	UBoxComponent* GetHullBody() const { return HullBody; }

	/** Direct control entry points (also used by tests). */
	void SetThrottleInput(float Value) { ThrottleInput = FMath::Clamp(Value, -1.f, 1.f); }
	void SetSteerInput(float Value) { SteerInput = FMath::Clamp(Value, -1.f, 1.f); }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Boat")
	float MassKg = 900.f;

	/** Forward thrust at full throttle (N x 100, i.e. kg*cm/s^2). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Boat")
	float MaxThrust = 270000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Boat")
	float ReverseThrustScale = 0.4f;

	/** Throttle lever change per second while W/S is held. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Boat")
	float ThrottleRate = 0.6f;

	/** Yaw angular acceleration (rad/s^2) at full rudder and reference speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Boat")
	float RudderYawAccel = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Boat")
	float RudderReferenceSpeed = 700.f;

	/** Radius (cm) in which docks (actors tagged "Dock") are considered for exit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Boat")
	float DockSearchRadius = 650.f;

protected:
	void ThrottleTriggered(const FInputActionValue& Value);
	void ThrottleCompleted(const FInputActionValue& Value);
	void SteerTriggered(const FInputActionValue& Value);
	void SteerCompleted(const FInputActionValue& Value);
	void NeutralPressed(const FInputActionValue& Value);
	void ExitPressed(const FInputActionValue& Value);
	void DockPressed(const FInputActionValue& Value);
	void CameraPressed(const FInputActionValue& Value);
	void LookTriggered(const FInputActionValue& Value);
	void HornPressed(const FInputActionValue& Value);
	void NavLightsPressed(const FInputActionValue& Value);
	void EnginePressed(const FInputActionValue& Value);
	void LookBehindStarted(const FInputActionValue& Value);
	void LookBehindCompleted(const FInputActionValue& Value);

	bool FindDockExit(FVector& OutLocation) const;
	bool FindWaterExit(FVector& OutLocation) const;
	bool IsCapsuleSpotFree(const FVector& Location) const;
	void ApplyCameraMode();
	void ApplyNavLights();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat")
	TObjectPtr<UBoxComponent> HullBody;

	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<UStaticMeshComponent> HullMesh;

	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<UStaticMeshComponent> BowMesh;

	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<UStaticMeshComponent> ConsoleMesh;

	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<UStaticMeshComponent> WindshieldMesh;

	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<USceneComponent> DriverSeat;

	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<USceneComponent> PropellerPoint;

	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<UPointLightComponent> PortLight;

	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<UPointLightComponent> StarboardLight;

	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<UPointLightComponent> SternLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat")
	TObjectPtr<UBuoyancyPhysicsComponent> Buoyancy;

	UPROPERTY(EditAnywhere, Category = "Istanbul|Input")
	TSoftObjectPtr<UInputMappingContext> BoatMappingContext;

	UPROPERTY(EditAnywhere, Category = "Istanbul|Input")
	TMap<FName, TSoftObjectPtr<UInputAction>> Actions;

private:
	TWeakObjectPtr<AIstanbulCharacter> Driver;
	bool bEngineRunning = false;
	bool bNavLightsOn = false;
	bool bLookBehind = false;
	float ThrottleInput = 0.f;
	float ThrottleLever = 0.f;
	float SteerInput = 0.f;
	float Steer = 0.f;
	FRotator LookOffset = FRotator::ZeroRotator;
	double LastLookTime = 0.0;
	EBoatCameraMode CameraMode = EBoatCameraMode::CloseChase;
};
