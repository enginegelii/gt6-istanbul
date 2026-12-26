// ISTANBUL - A LIVING CITY. Original project code.
//
// Editor-side helpers called from Tools/UnrealPython level generators (things Python cannot do on its own).

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "IstanbulGeoEditorLibrary.generated.h"

class ALandscape;
class UMaterialInterface;
class UStaticMesh;
class AActor;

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

	/**
	 * Builds (or rebuilds) a StaticMesh asset from a Tools/City ".ilcm" file. Material slots are named after the file's material names and
	 * resolved through Materials (Fallback when a name is missing). Collision is "complex as simple" when bCollision is set.
	 * Editor only; returns null in game builds.
	 */
	UFUNCTION(BlueprintCallable, Category = "Istanbul|City")
	static UStaticMesh* ImportCityMesh(const FString& FilePath, const FString& AssetPath, const TMap<FString, UMaterialInterface*>& Materials,
		UMaterialInterface* Fallback, bool bNanite, bool bCollision, bool bExactFallback);

	/**
	 * Adds one instanced component for Mesh to Owner and fills it from Tools/City instance files (float32[11] rows: location cm, yaw degrees,
	 * scale xyz, 4 custom data floats). Returns the number of instances.
	 */
	UFUNCTION(BlueprintCallable, Category = "Istanbul|City")
	static int32 AddCityInstances(AActor* Owner, UStaticMesh* Mesh, const TArray<FString>& Files, const FString& ComponentName, bool bCollision,
		float CullDistance, bool bCastShadow);

	/** Saves every dirty package under a content root (for example /Game/City). Returns the number saved. */
	UFUNCTION(BlueprintCallable, Category = "Istanbul|City")
	static int32 SaveCityPackages(const FString& ContentRoot);
};
