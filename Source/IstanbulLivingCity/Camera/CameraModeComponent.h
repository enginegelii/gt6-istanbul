// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CameraModeComponent.generated.h"

class USpringArmComponent;
class UCameraComponent;

UENUM(BlueprintType)
enum class EIstanbulCameraMode : uint8
{
	ThirdPerson,
	FirstPerson
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCameraModeChanged, EIstanbulCameraMode, NewMode);

/**
 * Switches an on-foot character between third- and first-person views and adjusts
 * rotation behaviour and body visibility accordingly. Event driven, no tick.
 */
UCLASS(ClassGroup = (Istanbul), meta = (BlueprintSpawnableComponent))
class ISTANBULLIVINGCITY_API UCameraModeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCameraModeComponent();

	void Initialize(USpringArmComponent* InBoom, UCameraComponent* InThirdPerson, UCameraComponent* InFirstPerson);

	UFUNCTION(BlueprintCallable, Category = "Istanbul|Camera")
	void SetMode(EIstanbulCameraMode NewMode);

	UFUNCTION(BlueprintCallable, Category = "Istanbul|Camera")
	void ToggleMode();

	UFUNCTION(BlueprintPure, Category = "Istanbul|Camera")
	EIstanbulCameraMode GetMode() const { return Mode; }

	UPROPERTY(BlueprintAssignable, Category = "Istanbul|Camera")
	FOnCameraModeChanged OnCameraModeChanged;

private:
	void ApplyMode();

public:
	/** Re-applies first/third person visibility after the visible body changed. */
	void RefreshBodyVisibility() { ApplyMode(); }

	UPROPERTY(Transient)
	TObjectPtr<USpringArmComponent> Boom;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> ThirdPersonCamera;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	UPROPERTY(VisibleInstanceOnly, Category = "Istanbul|Camera")
	EIstanbulCameraMode Mode = EIstanbulCameraMode::ThirdPerson;
};
