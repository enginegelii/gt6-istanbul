// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "IstanbulWaterSubsystem.generated.h"

class AIstanbulWaterVolume;

/** Registry of gameplay water bodies and surface queries (no actor iteration per query). */
UCLASS()
class ISTANBULLIVINGCITY_API UIstanbulWaterSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UIstanbulWaterSubsystem* Get(const UObject* WorldContext);

	void RegisterWater(AIstanbulWaterVolume* Volume);
	void UnregisterWater(AIstanbulWaterVolume* Volume);

	/** Water surface height at the XY of Location. Returns false when there is no water there. */
	UFUNCTION(BlueprintCallable, Category = "Istanbul|Water")
	bool GetWaterSurfaceZ(const FVector& Location, float& OutSurfaceZ) const;

	AIstanbulWaterVolume* FindWaterAt(const FVector& Location) const;

private:
	TArray<TWeakObjectPtr<AIstanbulWaterVolume>> WaterVolumes;
};
