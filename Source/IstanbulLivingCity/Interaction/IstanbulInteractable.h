// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "IstanbulInteractable.generated.h"

UINTERFACE(MinimalAPI, BlueprintType)
class UIstanbulInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Anything the player can interact with (doors, vendors, lights, vehicles, NPCs).
 * Implementable in C++ or Blueprint.
 */
class ISTANBULLIVINGCITY_API IIstanbulInteractable
{
	GENERATED_BODY()

public:
	/** Short, localized verb phrase shown in the prompt, e.g. "Lambayı yak". */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Istanbul|Interaction")
	FText GetInteractionPrompt(AActor* Interactor) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Istanbul|Interaction")
	bool CanInteract(AActor* Interactor) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Istanbul|Interaction")
	void Interact(AActor* Interactor);
};
