// ISTANBUL - A LIVING CITY. Original project code.
//
// Galata first-pass slice test (map generated from OSM + Copernicus DEM by Tools/GIS + Tools/UnrealPython/create_galata_map.py).
// Run (headless):  UnrealEditor-Cmd <uproject> /Game/Maps/L_Galata -game -nullrhi -unattended
//                  -ExecCmds="Automation RunTests Istanbul.Galata" -TestExit="Automation Test Queue Empty"
//
// Checks: georeferencing agrees with the Python pipeline, player spawns on the ground beside Galata Tower,
// tower ground height above sea level is close to the reference, the boat floats at the Karakoy quay,
// and the character really walks (injected input, real movement) from the tower to the Karakoy shore.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GeoReferencingSystem.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Marine/IstanbulBoat.h"
#include "Marine/IstanbulWaterSubsystem.h"
#include "Player/IstanbulCharacter.h"
#include "Tests/AutomationCommon.h"

namespace IstanbulGalataTests
{
	// Reference values (Tools/GIS/galata_config.json -> tower_reference).
	constexpr double TowerGroundReferenceM = 35.0;   // TDV Islam Ansiklopedisi; other sources differ
	constexpr double TowerGroundToleranceM = 15.0;   // DEM is a surface model, sources disagree (35..61 m)
	constexpr double TowerHeightM = 62.59;

	static UWorld* FindGameWorld()
	{
		if (!GEngine) { return nullptr; }
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if ((Context.WorldType == EWorldType::Game || Context.WorldType == EWorldType::PIE) && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	static bool GroundZ(UWorld* World, const FVector2D& XY, const AActor* Ignore, double& OutZ)
	{
		FHitResult Hit;
		FCollisionQueryParams Params(TEXT("GalataGround"), false, Ignore);
		const FVector Start(XY.X, XY.Y, 50000.0), End(XY.X, XY.Y, -5000.0);
		if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
		{
			OutZ = Hit.ImpactPoint.Z;
			return true;
		}
		return false;
	}
}

class FIstanbulGalataScenario : public IAutomationLatentCommand
{
public:
	explicit FIstanbulGalataScenario(FAutomationTestBase* InTest) : Test(InTest) {}

	virtual bool Update() override
	{
		const double Now = FPlatformTime::Seconds();
		if (PhaseStart == 0.0) { PhaseStart = Now; }
		const double T = Now - PhaseStart;

		switch (Phase)
		{
		case 0: return Setup(T);
		case 1: return CheckStatic(T);
		case 2: return WalkRoute(Now, T);
		default: return true;
		}
	}

private:
	bool Setup(double T)
	{
		World = IstanbulGalataTests::FindGameWorld();
		PC = World ? World->GetFirstPlayerController() : nullptr;
		Character = PC ? Cast<AIstanbulCharacter>(PC->GetPawn()) : nullptr;
		if (!Character)
		{
			if (T > 15.0) { Test->AddError(TEXT("Player character not found.")); return true; }
			return false;
		}
		for (TActorIterator<AIstanbulBoat> It(World); It; ++It) { Boat = *It; break; }
		TArray<TPair<FString, FVector>> Points;
		for (TActorIterator<ATargetPoint> It(World); It; ++It)
		{
			if (It->Tags.Contains(TEXT("GalataRoute")) && It->Tags.Num() > 1)
			{
				Points.Emplace(It->Tags[1].ToString(), It->GetActorLocation());
			}
			if (It->Tags.Contains(TEXT("KarakoyShore")))
			{
				Shore = *It;
			}
		}
		Points.Sort([](const TPair<FString, FVector>& A, const TPair<FString, FVector>& B) { return A.Key < B.Key; });
		for (const TPair<FString, FVector>& P : Points) { Route.Add(P.Value); }
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->Tags.Contains(TEXT("GalataTowerShaft"))) { TowerShaft = *It; }
		}
		Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
		IA_Move = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
		Test->TestNotNull(TEXT("Boat exists"), Boat.Get());
		Test->TestNotNull(TEXT("Galata Tower exists"), TowerShaft.Get());
		Test->TestNotNull(TEXT("Karakoy shore marker exists"), Shore.Get());
		Test->TestTrue(TEXT("Walking route has points"), Route.Num() > 10);
		if (!Boat.IsValid() || !TowerShaft.IsValid() || !Shore.IsValid() || Route.Num() <= 10 || !Input || !IA_Move)
		{
			Test->AddError(TEXT("Galata map content incomplete."));
			return true;
		}
		Next();
		return false;
	}

	bool CheckStatic(double T)
	{
		if (T < 4.0) { return false; } // let the character land and the boat settle

		// 1) Georeferencing: engine origin = tower; the Python pipeline's projection agrees with the plugin's PROJ.
		if (AGeoReferencingSystem* Geo = AGeoReferencingSystem::GetGeoReferencingSystem(World))
		{
			FVector OriginEngine;
			Geo->GeographicToEngine(FGeographicCoordinates(Geo->OriginLongitude, Geo->OriginLatitude, 0.0), OriginEngine);
			Test->AddInfo(FString::Printf(TEXT("GeoReferencing origin (%.7f, %.7f) -> engine %s"), Geo->OriginLatitude, Geo->OriginLongitude, *OriginEngine.ToCompactString()));
			Test->TestTrue(TEXT("Geo origin maps to engine origin"), OriginEngine.Size() < 5.0);
			for (const FName& Tag : Shore->Tags)
			{
				FString S = Tag.ToString(), LatS, LonS;
				if (S.RemoveFromStart(TEXT("LatLon=")) && S.Split(TEXT(","), &LatS, &LonS))
				{
					FVector Engine;
					Geo->GeographicToEngine(FGeographicCoordinates(FCString::Atod(*LonS), FCString::Atod(*LatS), 0.0), Engine);
					const double Err = FVector2D::Distance(FVector2D(Engine), FVector2D(Shore->GetActorLocation()));
					Test->AddInfo(FString::Printf(TEXT("Karakoy shore %s,%s: plugin %s, pipeline %s, error %.1f cm"), *LatS, *LonS,
						*FVector2D(Engine).ToString(), *FVector2D(Shore->GetActorLocation()).ToString(), Err));
					Test->TestTrue(TEXT("Pipeline projection matches GeoReferencing within 50 cm"), Err < 50.0);
				}
			}
		}
		else
		{
			Test->AddError(TEXT("No GeoReferencingSystem in the map."));
		}

		// 2) Spawn beside the tower, standing on the ground.
		const FVector Tower = TowerShaft->GetActorLocation();
		const FVector Pos = Character->GetActorLocation();
		const double DistM = FVector2D::Distance(FVector2D(Pos), FVector2D(Tower)) / 100.0;
		double FeetGround = 0.0;
		IstanbulGalataTests::GroundZ(World, FVector2D(Pos), Character, FeetGround);
		const double FeetZ = Pos.Z - Character->GetSimpleCollisionHalfHeight();
		Test->AddInfo(FString::Printf(TEXT("Spawn: %.1f m from tower centre, feet Z %.1f m, ground below %.1f m, walking %d"),
			DistM, FeetZ / 100.0, FeetGround / 100.0, Character->GetCharacterMovement()->IsMovingOnGround() ? 1 : 0));
		Test->TestTrue(TEXT("Player spawns within 40 m of Galata Tower"), DistM < 40.0);
		Test->TestTrue(TEXT("Player stands on the ground"), Character->GetCharacterMovement()->IsMovingOnGround() && FMath::Abs(FeetZ - FeetGround) < 60.0);

		// 3) Tower ground above sea level.
		float SeaZ = 0.f;
		UIstanbulWaterSubsystem* Water = UIstanbulWaterSubsystem::Get(World);
		const bool bWater = Water && Water->GetWaterSurfaceZ(Boat->GetActorLocation(), SeaZ);
		Test->TestTrue(TEXT("Golden Horn water exists at the boat"), bWater);
		double Sum = 0.0;
		int32 N = 0;
		const double R = TowerShaft->GetComponentsBoundingBox().GetExtent().X + 300.0;
		for (int32 i = 0; i < 8; ++i)
		{
			const double A = i * PI / 4.0;
			double Z;
			if (IstanbulGalataTests::GroundZ(World, FVector2D(Tower.X + R * FMath::Cos(A), Tower.Y + R * FMath::Sin(A)), Character, Z) && Z < Tower.Z)
			{
				Sum += Z;
				++N;
			}
		}
		const double GroundM = N ? (Sum / N - SeaZ) / 100.0 : -1.0;
		const double TowerTopM = (TowerShaft->GetComponentsBoundingBox().Max.Z) / 100.0;
		Test->AddInfo(FString::Printf(TEXT("Tower ground %.1f m above sea level (reference %.0f +/- %.0f m), %d samples; sea Z %.1f cm"),
			GroundM, IstanbulGalataTests::TowerGroundReferenceM, IstanbulGalataTests::TowerGroundToleranceM, N, SeaZ));
		Test->TestTrue(TEXT("Tower ground height above the sea is close to the reference"),
			FMath::Abs(GroundM - IstanbulGalataTests::TowerGroundReferenceM) <= IstanbulGalataTests::TowerGroundToleranceM);
		double MaxZ = -1e9;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->Tags.Contains(TEXT("GalataTower"))) { MaxZ = FMath::Max(MaxZ, It->GetComponentsBoundingBox().Max.Z); }
		}
		const double HeightM = (MaxZ / 100.0) - (N ? Sum / N / 100.0 : 0.0);
		Test->AddInfo(FString::Printf(TEXT("Tower height above its ground %.1f m (reference %.2f m to roof tip, 66.9 m with finial); shaft top %.1f m"),
			HeightM, IstanbulGalataTests::TowerHeightM, TowerTopM));
		Test->TestTrue(TEXT("Tower height is realistic"), HeightM > 60.0 && HeightM < 72.0);

		// 4) Boat floats at the Karakoy quay.
		AIstanbulBoat* B = Boat.Get();
		const FVector BL = B->GetActorLocation();
		Test->AddInfo(FString::Printf(TEXT("Boat: Z %.1f cm (sea %.1f), pitch %.1f, roll %.1f, submerged %.2f, %.0f m from Karakoy shore marker"),
			BL.Z, SeaZ, B->GetActorRotation().Pitch, B->GetActorRotation().Roll, B->GetSubmergedFraction(),
			FVector2D::Distance(FVector2D(BL), FVector2D(Shore->GetActorLocation())) / 100.0));
		Test->TestTrue(TEXT("Boat floats at sea level"), BL.Z > SeaZ - 30.f && BL.Z < SeaZ + 80.f && B->GetSubmergedFraction() > 0.05f);
		Test->TestTrue(TEXT("Boat is level"), FMath::Abs(B->GetActorRotation().Pitch) < 10.f && FMath::Abs(B->GetActorRotation().Roll) < 10.f);
		Test->TestTrue(TEXT("Boat is at the Karakoy quay"), FVector2D::Distance(FVector2D(BL), FVector2D(Shore->GetActorLocation())) < 3000.0);

		// Start the walk from the route's first point.
		WalkStart = Character->GetActorLocation();
		StartZ = WalkStart.Z;
		Next();
		return false;
	}

	bool WalkRoute(double Now, double T)
	{
		if (Index >= Route.Num())
		{
			const FVector P = Character->GetActorLocation();
			const double ToShore = FVector2D::Distance(FVector2D(P), FVector2D(Shore->GetActorLocation())) / 100.0;
			Test->AddInfo(FString::Printf(TEXT("Walked the route: %d waypoints, %.0f m travelled in %.0f s, descended %.1f m, ended %.1f m from the Karakoy shore, max stall %.1f s"),
				Route.Num(), Travelled / 100.0, T, (StartZ - P.Z) / 100.0, ToShore, MaxStall));
			Test->TestTrue(TEXT("Character walked from the tower down to the Karakoy shore"), ToShore < 25.0 && (StartZ - P.Z) > 2000.0);
			Test->TestFalse(TEXT("Character never ended up in the water"), bEnteredWater);
			return true;
		}
		const FVector P = Character->GetActorLocation();
		if (LastPos.IsZero()) { LastPos = P; LastProgress = Now; }
		Travelled += FVector2D::Distance(FVector2D(P), FVector2D(LastPos));
		LastPos = P;
		if (Character->IsSwimming()) { bEnteredWater = true; }

		const FVector Target = Route[Index];
		const FVector2D Delta = FVector2D(Target) - FVector2D(P);
		const double Dist = Delta.Size();
		if (Dist < 250.0)
		{
			++Index;
			LastProgress = Now;
			BestDist = 1e12;
			return false;
		}
		if (Dist < BestDist - 30.0)
		{
			BestDist = Dist;
			MaxStall = FMath::Max(MaxStall, Now - LastProgress);
			LastProgress = Now;
		}
		if (Now - LastProgress > 6.0)
		{
			Test->AddError(FString::Printf(TEXT("Stuck at %s on the way to waypoint %d/%d %s (%.1f m away)."),
				*P.ToCompactString(), Index, Route.Num(), *Target.ToCompactString(), Dist / 100.0));
			return true;
		}
		if (T > 600.0)
		{
			Test->AddError(TEXT("Walk timed out after 600 s."));
			return true;
		}
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
		PC->SetControlRotation(FRotator(0.f, Yaw, 0.f));
		Input->InjectInputForAction(IA_Move, FInputActionValue(FVector2D(0.f, 1.f)), {}, {});
		return false;
	}

	void Next()
	{
		++Phase;
		PhaseStart = FPlatformTime::Seconds();
	}

	FAutomationTestBase* Test;
	int32 Phase = 0;
	double PhaseStart = 0.0;
	UWorld* World = nullptr;
	APlayerController* PC = nullptr;
	AIstanbulCharacter* Character = nullptr;
	TWeakObjectPtr<AIstanbulBoat> Boat;
	TWeakObjectPtr<AActor> TowerShaft;
	TWeakObjectPtr<AActor> Shore;
	TArray<FVector> Route;
	UEnhancedInputLocalPlayerSubsystem* Input = nullptr;
	UInputAction* IA_Move = nullptr;
	int32 Index = 0;
	FVector WalkStart = FVector::ZeroVector;
	FVector LastPos = FVector::ZeroVector;
	double StartZ = 0.0;
	double Travelled = 0.0;
	double LastProgress = 0.0;
	double BestDist = 1e12;
	double MaxStall = 0.0;
	bool bEnteredWater = false;
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIstanbulGalataSliceTest, "Istanbul.Galata.Slice",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FIstanbulGalataSliceTest::RunTest(const FString& Parameters)
{
	UWorld* World = IstanbulGalataTests::FindGameWorld();
	const FString CurrentMap = World ? World->GetOutermost()->GetName() : FString();
	if (!CurrentMap.EndsWith(TEXT("L_Galata")))
	{
		AddError(FString::Printf(TEXT("Run this test with the game started on /Game/Maps/L_Galata (current: '%s')."), *CurrentMap));
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FIstanbulGalataScenario(this));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
