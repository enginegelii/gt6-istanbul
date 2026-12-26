// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/IstanbulInteractable.h"
#include "Subsystems/WorldSubsystem.h"
#include "StreetPropSubsystem.generated.h"

class UBoxComponent;
class USphereComponent;
class UInstancedStaticMeshComponent;
class UStaticMesh;

/** A street object that has been knocked loose: a rigid body with the look of the instance it replaced. */
UCLASS()
class ISTANBULLIVINGCITY_API AIstanbulStreetProp : public AActor
{
	GENERATED_BODY()

public:
	AIstanbulStreetProp();

	void Init(UStaticMesh* Mesh, const FTransform& InstanceWorld, TConstArrayView<float> CustomData, float MassKg, float PoleRadius);

	UBoxComponent* GetBox() const { return Box; }

protected:
	UFUNCTION()
	void OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UBoxComponent> Box;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UInstancedStaticMeshComponent> Visual;

	float Mass = 10.f;
	double LastSound = 0.0;
};

/** Invisible interaction spot that the prop subsystem keeps on the bench nearest to the player ("Otur"). */
UCLASS()
class ISTANBULLIVINGCITY_API AIstanbulSeatSpot : public AActor, public IIstanbulInteractable
{
	GENERATED_BODY()

public:
	AIstanbulSeatSpot();

	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;

	/** Pelvis position and facing of someone sitting here, world space. */
	FVector SeatLocation = FVector::ZeroVector;
	FRotator SeatFacing = FRotator::ZeroRotator;
	float PelvisHeight = 56.f;

protected:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> Sphere;
};

/**
 * Makes the instanced street furniture physical on demand. The city places tens of thousands of bins, containers, cafe tables,
 * parasols and simit carts as static instances (cheap). When the player's vehicle is about to hit one - or the player walks into
 * it - the instance is swapped for a simulated rigid body at the same place, so it is knocked over, pushed and thrown by the
 * real physics engine. Also offers the nearest bench as a place to sit.
 */
UCLASS()
class ISTANBULLIVINGCITY_API UStreetPropSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UStreetPropSubsystem, STATGROUP_Tickables); }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Props")
	int32 GetNumProps() const { return Props.Num(); }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Props")
	int32 GetNumBenches() const { return Benches.Num(); }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Props")
	int32 GetNumKnockedLoose() const { return NumKnocked; }

	/** Trees whose trunks become solid when the player is near (the tree meshes themselves are instanced without collision). */
	UFUNCTION(BlueprintPure, Category = "Istanbul|Props")
	int32 GetNumTrees() const { return Trees.Num(); }

	/** Nearest tree trunk (ground point). */
	bool FindNearestTree(const FVector& Location, float MaxDistance, FVector& OutLocation) const;

	/** Nearest still-standing prop / bench to a location. Return false when there is none within MaxDistance. */
	bool FindNearestProp(const FVector& Location, float MaxDistance, FVector& OutLocation) const;
	bool FindNearestBench(const FVector& Location, float MaxDistance, FVector& OutSeat, FRotator& OutFacing) const;

	/** Swaps every standing prop within Radius of Location for a rigid body. Returns how many. */
	int32 KnockLooseAround(const FVector& Location, float Radius);

	/** At most this many loose props exist; the oldest are removed first. */
	UPROPERTY(EditAnywhere, Category = "Istanbul|Props")
	int32 MaxLoose = 60;

private:
	struct FKind
	{
		const TCHAR* Mesh;
		float MassKg;
		float PoleRadius; // > 0: collide as a thin post (parasol), not as the full bounding box
	};
	struct FProp
	{
		int32 Component;
		int32 Instance;
		FVector Location;
		bool bLoose;
	};
	static FIntPoint Cell(const FVector& P) { return FIntPoint(FMath::FloorToInt(P.X / 1500.f), FMath::FloorToInt(P.Y / 1500.f)); }
	AIstanbulStreetProp* KnockLoose(int32 PropIndex);

	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Components;
	TArray<FKind> ComponentKinds;
	TArray<FProp> Props;
	TMap<FIntPoint, TArray<int32>> Grid;
	TArray<FTransform> Benches;
	TMap<FIntPoint, TArray<int32>> BenchGrid;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AIstanbulStreetProp>> Loose;

	UPROPERTY(Transient)
	TObjectPtr<AIstanbulSeatSpot> SeatSpot;

	struct FTree
	{
		FVector Location;
		float Radius;
	};
	void UpdateTrunks(const FVector& Focus);

	TArray<FTree> Trees;
	TMap<FIntPoint, TArray<int32>> TreeGrid;

	UPROPERTY(Transient)
	TObjectPtr<AActor> TrunkActor;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UCapsuleComponent>> Trunks;

	FVector LastTrunkFocus = FVector(1e9f, 0.f, 0.f);
	int32 NumKnocked = 0;
};
