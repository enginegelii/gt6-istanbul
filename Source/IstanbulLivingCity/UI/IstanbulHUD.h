// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "IstanbulHUD.generated.h"

/**
 * Minimal development HUD (canvas based): interaction prompt and a controls hint.
 * Will be replaced by the UMG/CommonUI interface in the UI phase.
 */
UCLASS()
class ISTANBULLIVINGCITY_API AIstanbulHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|HUD")
	bool bShowIstanbulHud = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|HUD")
	bool bShowControlsHint = true;
};
