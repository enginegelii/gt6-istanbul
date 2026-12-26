// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TrafficWorldSubsystem.generated.h"

class AIstanbulCar;

/** One driving lane of the road graph exported by Tools/City/city.py (network.json). */
struct FTrafficLane
{
	TArray<FVector> Points;
	TArray<float> Distance; // cumulative length at each point
	TArray<float> CurveSpeed; // comfortable speed at each point, cm/s
	TArray<int32> Next;
	float Length = 0.f;
	float SpeedLimit = 800.f;
	bool bSignal = false;
	int32 Phase = 0;
	float SignalOffset = 0.f;
	FVector2D Mid = FVector2D::ZeroVector;
};

struct FTrafficAgent
{
	TWeakObjectPtr<AIstanbulCar> Car;
	int32 Lane = INDEX_NONE;
	int32 NextLane = INDEX_NONE;
	float S = 0.f;          // distance along the lane; beyond Length the car is on the connector to NextLane
	float ConnectorLength = 0.f;
	float Speed = 0.f;
	float Temper = 1.f;     // personal speed factor
	float HalfLength = 220.f;
	float Blocked = 0.f;    // seconds standing behind something
	float ObstacleGap = -1.f;
	float NextProbe = 0.f;
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	float Steer = 0.f;
};

/**
 * Autonomous traffic: cars follow lanes, keep a following distance (intelligent driver model), slow for bends, stop for red lights,
 * give way at junctions and brake for the player, pedestrians and anything else in the way. Cars only appear and disappear far from
 * the player or outside the view. The player can stop a car and take it (the car then becomes a normal physics car).
 */
UCLASS()
class ISTANBULLIVINGCITY_API UTrafficWorldSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UTrafficWorldSubsystem, STATGROUP_Tickables); }

	/** Loads a lane graph (network.json). Returns false when the file is missing or empty. */
	bool LoadNetwork(const FString& FilePath);

	/** The player took this car: traffic forgets it. */
	void ReleaseCar(AIstanbulCar* Car);

	UFUNCTION(BlueprintPure, Category = "Istanbul|Traffic")
	int32 GetNumLanes() const { return Lanes.Num(); }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Traffic")
	int32 GetNumCars() const { return Agents.Num(); }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Traffic")
	float GetAverageSpeedKmh() const;

	/** True when the light for this lane is green (lanes without a signal are always green). */
	bool IsGreen(const FTrafficLane& Lane, float& OutSecondsToChange) const;

	/** Rush hours and night change how many cars are wanted (1 = normal). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Traffic")
	float DensityScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Traffic")
	int32 MaxCars = 44;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Traffic")
	float SpawnRadiusMin = 9000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Traffic")
	float SpawnRadiusMax = 26000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Traffic")
	float DespawnRadius = 32000.f;

	/** Tests can spawn deterministically. Returns the car or null. */
	AIstanbulCar* SpawnCarOnLane(int32 LaneIndex, float Distance);

	const TArray<FTrafficLane>& GetLanes() const { return Lanes; }
	const TArray<FTrafficAgent>& GetAgents() const { return Agents; }

private:
	bool GetViewPoint(FVector& OutLocation, FVector& OutForward) const;
	void TrySpawn(const FVector& ViewLocation, const FVector& ViewForward);
	void UpdateAgent(FTrafficAgent& Agent, int32 Index, float DeltaTime, const FVector& ViewLocation);
	void SamplePose(const FTrafficAgent& Agent, float Offset, FVector& OutLocation, FVector& OutTangent) const;
	float ProbeObstacle(const FTrafficAgent& Agent, float LookAhead) const;
	int32 ChooseNext(int32 LaneIndex);
	void RemoveAgent(int32 Index);

	TArray<FTrafficLane> Lanes;
	TArray<FTrafficAgent> Agents;
	TMap<FIntPoint, TArray<int32>> LaneGrid;
	FRandomStream Random;
	float SpawnTimer = 0.f;
	float SignalClock = 0.f;
};
