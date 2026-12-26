// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "EconomySubsystem.generated.h"

/** The player's wallet in Turkish Lira. Sandbox mode never runs out. */
UCLASS()
class ISTANBULLIVINGCITY_API UEconomySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Istanbul|Economy")
	int32 GetBalance() const { return Balance; }

	UFUNCTION(BlueprintCallable, Category = "Istanbul|Economy")
	bool TrySpend(int32 Amount)
	{
		if (bSandbox)
		{
			return true;
		}
		if (Amount > Balance)
		{
			return false;
		}
		Balance -= Amount;
		return true;
	}

	UFUNCTION(BlueprintCallable, Category = "Istanbul|Economy")
	void Earn(int32 Amount) { Balance += FMath::Max(0, Amount); }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Istanbul|Economy")
	bool bSandbox = false;

private:
	UPROPERTY()
	int32 Balance = 2500;
};
