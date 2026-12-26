// ISTANBUL - A LIVING CITY. Original project code.
//
// City map automation test: player start on the waterfront, a parked car (enter, drive, exit), traffic and pedestrians.
// Run (headless):  UnrealEditor-Cmd <uproject> /Game/Maps/L_Istanbul -game -nullrhi
//                  -ExecCmds="Automation RunTests Istanbul.City" -TestExit="Automation Test Queue Empty" -unattended

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Crowd/IstanbulPedestrian.h"
#include "Crowd/PedestrianWorldSubsystem.h"
#include "Economy/EconomySubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/IstanbulInteractable.h"
#include "Player/IstanbulCharacter.h"
#include "Tests/AutomationCommon.h"
#include "Traffic/TrafficWorldSubsystem.h"
#include "Vehicles/IstanbulCar.h"

class FIstanbulCityScenario : public IAutomationLatentCommand
{
public:
	explicit FIstanbulCityScenario(FAutomationTestBase* InTest) : Test(InTest) {}

	void Next(double Now) { ++Phase; PhaseStart = Now; }

	virtual bool Update() override
	{
		const double Now = FPlatformTime::Seconds();
		if (PhaseStart == 0.0)
		{
			PhaseStart = Now;
		}
		const double T = Now - PhaseStart;
		if (Phase == 0)
		{
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				if (Context.WorldType == EWorldType::Game && Context.World())
				{
					World = Context.World();
				}
			}
			PC = World ? World->GetFirstPlayerController() : nullptr;
			Character = PC ? Cast<AIstanbulCharacter>(PC->GetPawn()) : nullptr;
			if (!Character || !World->GetMapName().Contains(TEXT("L_Istanbul")))
			{
				Test->AddError(TEXT("Needs the L_Istanbul map with the player character."));
				return true;
			}
			Next(Now);
			return false;
		}
		if (Phase == 1)
		{
			// Let the player land and the world settle.
			if (T < 4.0)
			{
				return false;
			}
			const FVector P = Character->GetActorLocation();
			Test->AddInfo(FString::Printf(TEXT("Player at %s, walking=%d"), *P.ToString(), Character->GetCharacterMovement()->IsMovingOnGround()));
			Test->TestTrue(TEXT("Player stands on the waterfront promenade"), Character->GetCharacterMovement()->IsMovingOnGround() && P.Z > 100.f && P.Z < 500.f);
			for (TActorIterator<AIstanbulCar> It(World); It; ++It)
			{
				if (!It->IsAIControlled() && (!Car.IsValid() || FVector::Dist(It->GetActorLocation(), P) < FVector::Dist(Car->GetActorLocation(), P)))
				{
					Car = *It;
				}
			}
			if (!Car.IsValid())
			{
				Test->AddError(TEXT("No parked car on the map."));
				return true;
			}
			Test->AddInfo(FString::Printf(TEXT("Parked car at %s, wheels on ground %d"), *Car->GetActorLocation().ToString(), Car->GetWheelsOnGround()));
			Test->TestTrue(TEXT("Parked car rests on its wheels"), Car->GetWheelsOnGround() >= 3);
			Test->TestTrue(TEXT("Parked car is upright"), Car->GetActorUpVector().Z > 0.97f);
			Test->TestTrue(TEXT("Parked car stands still"), Car->GetSpeedKmh() < 2.f);
			// Walk up to the driver's door and get in.
			Character->SetActorLocation(Car->GetActorLocation() - Car->GetActorRightVector() * 190.f + FVector(0, 0, 60.f), false, nullptr, ETeleportType::TeleportPhysics);
			Test->TestTrue(TEXT("Car can be entered"), IIstanbulInteractable::Execute_CanInteract(Car.Get(), Character));
			IIstanbulInteractable::Execute_Interact(Car.Get(), Character);
			Next(Now);
			return false;
		}
		if (Phase == 2)
		{
			if (T < 0.5)
			{
				return false;
			}
			Test->TestTrue(TEXT("Player controls the car after entering"), PC->GetPawn() == Car.Get());
			Car->SetEngineRunning(true);
			Car->SetThrottleInput(1.f);
			DriveStart = Car->GetActorLocation();
			Next(Now);
			return false;
		}
		if (Phase == 3)
		{
			MaxSpeed = FMath::Max(MaxSpeed, Car->GetSpeedKmh());
			if (T < 2.5)
			{
				return false;
			}
			SpeedAtBrake = Car->GetSpeedKmh();
			Test->AddInfo(FString::Printf(TEXT("Car after 2.5 s of throttle: %.1f km/h (now %.1f), moved %.1f m, gear %d"), MaxSpeed, SpeedAtBrake, FVector::Dist(DriveStart, Car->GetActorLocation()) / 100.f, Car->GetGear()));
			Test->TestTrue(TEXT("Car accelerates"), MaxSpeed > 20.f);
			Test->TestTrue(TEXT("Car moved forward"), FVector::Dist(DriveStart, Car->GetActorLocation()) > 500.f);
			Car->SetThrottleInput(-1.f); // brake
			Next(Now);
			return false;
		}
		if (Phase == 4)
		{
			if (T < 3.5 && Car->GetSpeedKmh() > 3.f)
			{
				return false;
			}
			Test->AddInfo(FString::Printf(TEXT("Braking from %.1f km/h took %.1f s"), SpeedAtBrake, T));
			Test->TestTrue(TEXT("Car was still rolling when the brakes went on"), SpeedAtBrake > 15.f);
			Test->TestTrue(TEXT("Braking is not instant"), T > 0.4);
			Test->TestTrue(TEXT("Car brakes to a stop"), Car->GetSpeedKmh() < 8.f);
			Car->SetThrottleInput(0.f);
			Car->SetHandbrake(true);
			Next(Now);
			return false;
		}
		if (Phase == 5)
		{
			if (T < 1.5)
			{
				return false;
			}
			Test->TestTrue(TEXT("Player can leave the car"), Car->RequestExit(false));
			Next(Now);
			return false;
		}
		if (Phase == 6)
		{
			if (T < 1.0)
			{
				return false;
			}
			Test->TestTrue(TEXT("Player is on foot again"), PC->GetPawn() == Character);
			Test->TestTrue(TEXT("Player stands next to the car"), FVector::Dist(Character->GetActorLocation(), Car->GetActorLocation()) < 500.f);
			Next(Now);
			return false;
		}
		if (Phase == 7)
		{
			// City life needs a little time to fill in around the player.
			UTrafficWorldSubsystem* Traffic = World->GetSubsystem<UTrafficWorldSubsystem>();
			UPedestrianWorldSubsystem* Crowd = World->GetSubsystem<UPedestrianWorldSubsystem>();
			if (T < 25.0)
			{
				if (Traffic)
				{
					MaxTrafficSpeed = FMath::Max(MaxTrafficSpeed, Traffic->GetAverageSpeedKmh());
				}
				return false;
			}
			Test->TestNotNull(TEXT("Traffic system exists"), Traffic);
			Test->TestNotNull(TEXT("Crowd system exists"), Crowd);
			if (Traffic && Crowd)
			{
				int32 Moving = 0, Walking = 0;
				for (const FTrafficAgent& A : Traffic->GetAgents())
				{
					Moving += A.Speed > 100.f ? 1 : 0;
				}
				for (TActorIterator<AIstanbulPedestrian> It(World); It; ++It)
				{
					Walking += It->GetVelocity().Size2D() > 40.f ? 1 : 0;
				}
				Test->AddInfo(FString::Printf(TEXT("Traffic: %d lanes, %d cars (%d moving), best average %.1f km/h. Crowd: %d walk lines, %d pedestrians (%d walking)."),
					Traffic->GetNumLanes(), Traffic->GetNumCars(), Moving, MaxTrafficSpeed, Crowd->GetNumWalkLines(), Crowd->GetNumPedestrians(), Walking));
				Test->TestTrue(TEXT("Lane graph loaded"), Traffic->GetNumLanes() > 500);
				Test->TestTrue(TEXT("Traffic cars are out"), Traffic->GetNumCars() >= 8);
				Test->TestTrue(TEXT("Traffic is moving"), Moving >= 3);
				Test->TestTrue(TEXT("Pedestrians are out"), Crowd->GetNumPedestrians() >= 10);
				Test->TestTrue(TEXT("Pedestrians are walking"), Walking >= 5);
			}
			// Talk to the closest person and buy a simit from the closest vendor.
			AIstanbulPedestrian* Nearest = nullptr;
			AIstanbulPedestrian* Vendor = nullptr;
			const FVector P = Character->GetActorLocation();
			for (TActorIterator<AIstanbulPedestrian> It(World); It; ++It)
			{
				AIstanbulPedestrian*& Slot = It->PedRole == EPedestrianRole::SimitVendor ? Vendor : Nearest;
				if (!Slot || FVector::Dist(It->GetActorLocation(), P) < FVector::Dist(Slot->GetActorLocation(), P))
				{
					Slot = *It;
				}
			}
			if (Nearest && Crowd)
			{
				IIstanbulInteractable::Execute_Interact(Nearest, Character);
				Test->AddInfo(FString::Printf(TEXT("Pedestrian says: %s"), *Crowd->GetCurrentLine().ToString()));
				Test->TestFalse(TEXT("Pedestrian answers in Turkish"), Crowd->GetCurrentLine().IsEmpty());
			}
			UEconomySubsystem* Economy = World->GetGameInstance()->GetSubsystem<UEconomySubsystem>();
			if (Vendor && Economy)
			{
				const int32 Before = Economy->GetBalance();
				IIstanbulInteractable::Execute_Interact(Vendor, Character);
				Test->TestEqual(TEXT("A simit costs 15 TL"), Economy->GetBalance(), Before - 15);
			}
			else
			{
				Test->AddError(TEXT("No simit vendor on the map."));
			}
			return true;
		}
		return true;
	}

private:
	FAutomationTestBase* Test;
	UWorld* World = nullptr;
	APlayerController* PC = nullptr;
	AIstanbulCharacter* Character = nullptr;
	TWeakObjectPtr<AIstanbulCar> Car;
	FVector DriveStart = FVector::ZeroVector;
	float MaxSpeed = 0.f;
	float SpeedAtBrake = 0.f;
	float MaxTrafficSpeed = 0.f;
	int32 Phase = 0;
	double PhaseStart = 0.0;
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIstanbulCityLifeTest, "Istanbul.City.DriveTrafficPeople",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FIstanbulCityLifeTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FIstanbulCityScenario(this));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
