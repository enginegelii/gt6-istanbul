// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "IstanbulInputSetupLibrary.generated.h"

class UInputMappingContext;
class UInputAction;

/**
 * Helpers used by the editor Python pipeline (Tools/UnrealPython/create_input_assets.py)
 * to fill Enhanced Input mapping contexts, including modifiers that are awkward to
 * construct from Python.
 */
UCLASS()
class ISTANBULLIVINGCITY_API UIstanbulInputSetupLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Removes every key mapping from the context. */
	UFUNCTION(BlueprintCallable, Category = "Istanbul|Input")
	static void ClearMappings(UInputMappingContext* Context);

	/**
	 * Adds Key -> Action with optional modifiers, applied in this order:
	 * dead zone, swizzle (YXZ), negate, scale by delta time, scalar.
	 */
	UFUNCTION(BlueprintCallable, Category = "Istanbul|Input")
	static bool AddKeyMapping(UInputMappingContext* Context, UInputAction* Action, FName KeyName,
		bool bDeadZone, bool bSwizzleYXZ, bool bNegateX, bool bNegateY, bool bScaleByDeltaTime, FVector Scalar);

	/** Number of key mappings in the context (for validation). */
	UFUNCTION(BlueprintPure, Category = "Istanbul|Input")
	static int32 GetMappingCount(const UInputMappingContext* Context);
};
