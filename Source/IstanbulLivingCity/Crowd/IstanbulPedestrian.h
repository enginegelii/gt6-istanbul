// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Interaction/IstanbulInteractable.h"
#include "IstanbulPedestrian.generated.h"

UENUM(BlueprintType)
enum class EPedestrianRole : uint8
{
	Resident,
	Tourist,
	OfficeWorker,
	Student,
	Elderly,
	Jogger,
	Fisherman,
	SimitVendor,
};

/**
 * A city pedestrian. Walks along the sidewalk lines exported with the map, steps around others, stops to talk when the player
 * interacts (natural Turkish lines), complains when bumped and is knocked over by cars. Vendors stand at their cart and sell.
 * The visible body comes from UIstanbulBodyComponent: a realistic body when that content is installed, the mannequin otherwise.
 */
UCLASS()
class ISTANBULLIVINGCITY_API AIstanbulPedestrian : public ACharacter, public IIstanbulInteractable
{
	GENERATED_BODY()

public:
	AIstanbulPedestrian();

	virtual void BeginPlay() override;

	class UIstanbulBodyComponent* GetBody() const { return BodyVisual; }

	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Pedestrian")
	EPedestrianRole PedRole = EPedestrianRole::Resident;

	/** Stands in place (vendors, fishermen). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Pedestrian")
	bool bStationary = false;

	/** 0 or 1: which of the two body types. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Pedestrian")
	int32 BodyVariant = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Pedestrian")
	float WalkSpeed = 135.f;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	TObjectPtr<class UIstanbulBodyComponent> BodyVisual;

	// Path state, driven by UPedestrianWorldSubsystem.
	int32 Line = INDEX_NONE;
	int32 Segment = 0;
	int32 Direction = 1;
	float SideOffset = 60.f;
	float PauseTime = 0.f;
	float StuckTime = 0.f;
	FVector LastLocation = FVector::ZeroVector;

	bool IsDown() const { return bDown; }
	void KnockDown(const FVector& Impulse);
	void UpdateDown(float DeltaSeconds);
	void FaceTowards(const FVector& Target, float DeltaSeconds);

private:
	UFUNCTION()
	void OnCapsuleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	void Say(const FText& Line) const;

	bool bDown = false;
	float DownTime = 0.f;
	float NextComplaint = 0.f;
	int32 LastLineIndex = INDEX_NONE;
};
