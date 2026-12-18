// ISTANBUL - A LIVING CITY. Original project code.
//
// Editor-side helpers called from Tools/UnrealPython level generators (things Python cannot do on its own).

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "IstanbulGeoEditorLibrary.generated.h"

class ALandscape;
class UMaterialInterface;

UCLASS()
class ISTANBULLIVINGCITY_API UIstanbulGeoEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Creates a Landscape in the editor world from a raw little-endian uint16 heightmap (.r16), row-major, SizeX * SizeY samples.
	 * World height of a sample = (Value - 32768) / 128 * Scale.Z. Location is the landscape's min (X, Y) corner.
	 * SizeX - 1 and SizeY - 1 must be multiples of QuadsPerSection * SectionsPerComponent. Editor only; returns null in game builds.
	 */
	UFUNCTION(BlueprintCallable, Category = "Istanbul|Geo", meta = (WorldContext = "WorldContextObject"))
	static ALandscape* CreateLandscapeFromR16(UObject* WorldContextObject, const FString& R16Path, int32 SizeX, int32 SizeY,
		int32 QuadsPerSection, int32 SectionsPerComponent, FVector Location, FVector Scale, UMaterialInterface* Material, const FString& Label);
};
