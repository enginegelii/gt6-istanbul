// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InteractionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInteractionFocusChanged, AActor*, NewFocus);

/**
 * Finds the best nearby interactable for its owner with a low-frequency timer
 * (no per-frame tick, no world-wide actor iteration) and triggers it on request.
 */
UCLASS(ClassGroup = (Istanbul), meta = (BlueprintSpawnableComponent))
class ISTANBULLIVINGCITY_API UInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInteractionComponent();

	/** Interacts with the current focus. Returns true if something was triggered. */
	UFUNCTION(BlueprintCallable, Category = "Istanbul|Interaction")
	bool TryInteract();

	/** Re-evaluates the focus immediately (normally done by the timer). */
	UFUNCTION(BlueprintCallable, Category = "Istanbul|Interaction")
	void UpdateFocus();

	/** Interacts with the best nearby interactable that also implements RequiredInterface (e.g. vehicles for F). */
	UFUNCTION(BlueprintCallable, Category = "Istanbul|Interaction")
	bool TryInteractWith(TSubclassOf<UInterface> RequiredInterface);

	UFUNCTION(BlueprintPure, Category = "Istanbul|Interaction")
	AActor* GetFocusedActor() const { return FocusedActor.Get(); }

	/** Prompt for the current focus, empty when nothing is focused. */
	UFUNCTION(BlueprintPure, Category = "Istanbul|Interaction")
	FText GetFocusPrompt() const;

	UPROPERTY(BlueprintAssignable, Category = "Istanbul|Interaction")
	FOnInteractionFocusChanged OnFocusChanged;

	/** Search radius in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Interaction")
	float InteractionRadius = 220.f;

	/** Minimum dot product between view/facing direction and direction to target. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Interaction")
	float MinFacingDot = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Interaction")
	float UpdateInterval = 0.1f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	FVector GetViewDirection() const;
	AActor* FindBestInteractable(TSubclassOf<UInterface> RequiredInterface) const;

	TWeakObjectPtr<AActor> FocusedActor;
	FTimerHandle UpdateTimer;
};
