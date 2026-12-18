// ISTANBUL - A LIVING CITY. Original project code.

#include "Marine/IstanbulWaterSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Marine/IstanbulWaterVolume.h"

UIstanbulWaterSubsystem* UIstanbulWaterSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UIstanbulWaterSubsystem>() : nullptr;
}

void UIstanbulWaterSubsystem::RegisterWater(AIstanbulWaterVolume* Volume)
{
	if (Volume)
	{
		WaterVolumes.AddUnique(Volume);
	}
}

void UIstanbulWaterSubsystem::UnregisterWater(AIstanbulWaterVolume* Volume)
{
	WaterVolumes.Remove(Volume);
}

AIstanbulWaterVolume* UIstanbulWaterSubsystem::FindWaterAt(const FVector& Location) const
{
	for (const TWeakObjectPtr<AIstanbulWaterVolume>& Weak : WaterVolumes)
	{
		AIstanbulWaterVolume* Volume = Weak.Get();
		if (Volume && Volume->ContainsXY(Location))
		{
			return Volume;
		}
	}
	return nullptr;
}

bool UIstanbulWaterSubsystem::GetWaterSurfaceZ(const FVector& Location, float& OutSurfaceZ) const
{
	if (const AIstanbulWaterVolume* Volume = FindWaterAt(Location))
	{
		OutSurfaceZ = Volume->GetSurfaceZ();
		return true;
	}
	return false;
}
