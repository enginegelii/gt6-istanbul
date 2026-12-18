// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "IstanbulVehicle.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UIstanbulVehicle : public UInterface
{
	GENERATED_BODY()
};

/** Marker + common API for anything the player can drive (boats now, cars later). */
class ISTANBULLIVINGCITY_API IIstanbulVehicle
{
	GENERATED_BODY()

public:
	/** Leave the vehicle. bDockOnly: only succeed when a dock/pier exit is available. */
	virtual bool RequestExit(bool bDockOnly) = 0;
	virtual bool HasDriver() const = 0;
};
