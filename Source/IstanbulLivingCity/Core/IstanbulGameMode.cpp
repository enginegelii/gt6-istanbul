// ISTANBUL - A LIVING CITY. Original project code.

#include "Core/IstanbulGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "IstanbulLivingCity.h"
#include "Vehicles/IstanbulCar.h"
#include "Player/IstanbulCharacter.h"
#include "Player/IstanbulPlayerController.h"
#include "UI/IstanbulHUD.h"

AIstanbulGameMode::AIstanbulGameMode()
{
	PrimaryActorTick.bCanEverTick = false;

	DefaultPawnClass = AIstanbulCharacter::StaticClass();
	PlayerControllerClass = AIstanbulPlayerController::StaticClass();
	HUDClass = AIstanbulHUD::StaticClass();
}

void AIstanbulGameMode::StartPlay()
{
	Super::StartPlay();
	UE_LOG(LogIstanbul, Log, TEXT("Istanbul - A Living City: game mode started."));
	EnsurePlayerMotorcycle();
}

bool AIstanbulGameMode::FindMotorcycleSpot(UWorld* World, const AActor* Ignore, FVector& OutGround, float& OutYaw, float& OutClear)
{
	// A few steps ahead of the start on the inland side of the promenade, at the first spot with a clear run-up (no tree, lamp, bench or car in the way).
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MotoSpot), false, Ignore);
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		const FVector Forward = It->GetActorForwardVector(), Right = It->GetActorRightVector();
		const FVector Start = It->GetActorLocation();
		static const FVector2D Offsets[] = { {420.f, 240.f}, {420.f, 120.f}, {560.f, 330.f}, {300.f, 200.f}, {700.f, 180.f}, {420.f, -150.f}, {250.f, 420.f}, {850.f, 260.f}, {420.f, 0.f}, {1100.f, 240.f}, {-300.f, 240.f} };
		OutYaw = It->GetActorRotation().Yaw;
		OutClear = -1.f;
		for (const FVector2D& Offset : Offsets)
		{
			FVector Candidate = Start + Forward * Offset.X + Right * Offset.Y;
			FHitResult Ground;
			if (!World->LineTraceSingleByChannel(Ground, Candidate + FVector(0.f, 0.f, 300.f), Candidate - FVector(0.f, 0.f, 600.f), ECC_Visibility, Params) || FMath::Abs(Ground.ImpactPoint.Z - Start.Z) > 250.f)
			{
				continue; // water or a different level
			}
			Candidate = Ground.ImpactPoint;
			if (OutClear < 0.f)
			{
				OutGround = Candidate; // at least stand on the ground if every candidate turns out to be cramped
				OutClear = 0.f;
			}
			// A box the size of the motorcycle, from ankle height up: low things (bollards, benches, kerbs of planters) count too.
			const FVector Chest = Candidate + FVector(0.f, 0.f, 75.f);
			const FQuat Facing = It->GetActorQuat();
			FHitResult Hit;
			const FCollisionShape Shape = FCollisionShape::MakeBox(FVector(60.f, 45.f, 50.f));
			const FCollisionShape Footprint = FCollisionShape::MakeBox(FVector(125.f, 60.f, 50.f));
			if (World->OverlapAnyTestByChannel(Chest, Facing, ECC_Visibility, Footprint, Params) || World->OverlapAnyTestByChannel(Chest, Facing, ECC_Vehicle, Footprint, Params))
			{
				continue;
			}
			float Clear = 1600.f;
			if (World->SweepSingleByChannel(Hit, Chest, Chest + Forward * 1600.f, Facing, ECC_Visibility, Shape, Params) || World->SweepSingleByChannel(Hit, Chest, Chest + Forward * 1600.f, Facing, ECC_Vehicle, Shape, Params))
			{
				Clear = Hit.Distance;
			}
			if (Clear > OutClear)
			{
				OutClear = Clear;
				OutGround = Candidate;
			}
			if (Clear >= 1500.f)
			{
				break;
			}
		}
		return OutClear >= 0.f;
	}
	return false;
}

void AIstanbulGameMode::EnsurePlayerMotorcycle()
{
	UWorld* World = GetWorld();
	if (!World || !World->GetMapName().Contains(TEXT("L_Istanbul")))
	{
		return;
	}
	for (TActorIterator<AIstanbulCar> It(World); It; ++It)
	{
		if (It->CarType == EIstanbulCarType::Motorcycle)
		{
			return; // the map already carries one (maps built after the motorcycle was added)
		}
	}
	FVector Spot;
	float Yaw = 0.f, BestClear = 0.f;
	if (FindMotorcycleSpot(World, nullptr, Spot, Yaw, BestClear))
	{
		const FTransform Where(FRotator(0.f, Yaw, 0.f), Spot + FVector(0.f, 0.f, 76.f));
		AIstanbulCar* Moto = World->SpawnActorDeferred<AIstanbulCar>(AIstanbulCar::StaticClass(), Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Moto)
		{
			Moto->CarType = EIstanbulCarType::Motorcycle;
			Moto->Paint = FLinearColor(0.62f, 0.04f, 0.03f);
			Moto->FinishSpawning(Where);
			UE_LOG(LogIstanbul, Log, TEXT("Motorcycle placed next to the start at %s (clear run-up %.0f cm)"), *Spot.ToCompactString(), BestClear);
		}
	}
}
