// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/IstanbulInteractable.h"
#include "IstanbulTestLamp.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

/**
 * Development test actor: a simple street lamp that can be switched on/off
 * through the interaction system. Uses only engine basic shapes.
 */
UCLASS()
class ISTANBULLIVINGCITY_API AIstanbulTestLamp : public AActor, public IIstanbulInteractable
{
	GENERATED_BODY()

public:
	AIstanbulTestLamp();

	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;

	UFUNCTION(BlueprintPure, Category = "Istanbul|Test")
	bool IsLampOn() const { return bIsOn; }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Test")
	int32 GetInteractionCount() const { return InteractionCount; }

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, Category = "Lamp")
	TObjectPtr<UStaticMeshComponent> Pole;

	UPROPERTY(VisibleAnywhere, Category = "Lamp")
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY(VisibleAnywhere, Category = "Lamp")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(EditAnywhere, Category = "Lamp")
	bool bIsOn = false;

	UPROPERTY(EditAnywhere, Category = "Lamp")
	float OnIntensity = 80.f; // candelas

private:
	void ApplyState();

	int32 InteractionCount = 0;
};
