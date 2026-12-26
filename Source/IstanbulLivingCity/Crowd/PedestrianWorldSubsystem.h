// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PedestrianWorldSubsystem.generated.h"

class AIstanbulPedestrian;

struct FWalkLine
{
	TArray<FVector> Points;
	float Width = 250.f;
	int32 Kind = 0; // 0 sidewalk, 1 footway, 2 quay promenade, 3 bridge
	float Length = 0.f;
};

/**
 * Street life: keeps a ring of pedestrians around the player on the map's walk lines. People appear and leave out of sight,
 * continue onto connected sidewalks, keep right, pause now and then and react to the player (see AIstanbulPedestrian).
 */
UCLASS()
class ISTANBULLIVINGCITY_API UPedestrianWorldSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UPedestrianWorldSubsystem, STATGROUP_Tickables); }

	bool LoadNetwork(const FString& FilePath);
	void RegisterStationary(AIstanbulPedestrian* Pedestrian);

	/** A spoken line, shown as a subtitle by the HUD. */
	void ShowLine(const FText& Line, float Seconds);
	FText GetCurrentLine() const;

	AIstanbulPedestrian* SpawnOnLine(int32 LineIndex, int32 Segment);

	UFUNCTION(BlueprintPure, Category = "Istanbul|Crowd")
	int32 GetNumPedestrians() const { return Walkers.Num(); }

	UFUNCTION(BlueprintPure, Category = "Istanbul|Crowd")
	int32 GetNumWalkLines() const { return Lines.Num(); }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Crowd")
	int32 MaxPedestrians = 42;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Crowd")
	float SpawnRadiusMin = 2200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Crowd")
	float SpawnRadiusMax = 8500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Crowd")
	float DespawnRadius = 11000.f;

private:
	void TrySpawn(const FVector& ViewLocation, const FVector& ViewForward);
	void UpdateWalker(AIstanbulPedestrian* Walker, float DeltaTime, const FVector& PlayerLocation);
	int32 FindContinuation(const FVector& From, int32 Exclude, int32& OutSegment, int32& OutDirection);

	TArray<FWalkLine> Lines;
	TMap<FIntPoint, TArray<int32>> Grid;      // lines by cell (every point)
	TArray<TWeakObjectPtr<AIstanbulPedestrian>> Walkers;
	TArray<TWeakObjectPtr<AIstanbulPedestrian>> Stationary;
	FRandomStream Random;
	float SpawnTimer = 0.f;
	FText CurrentLine;
	float LineUntil = 0.f;
};
