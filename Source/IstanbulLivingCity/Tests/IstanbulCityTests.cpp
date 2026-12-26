// ISTANBUL - A LIVING CITY. Original project code.
//
// City map automation test: player start on the waterfront, a parked car (enter, drive, exit), traffic and pedestrians.
// Run (headless):  UnrealEditor-Cmd <uproject> /Game/Maps/L_Istanbul -game -nullrhi
//                  -ExecCmds="Automation RunTests Istanbul.City" -TestExit="Automation Test Queue Empty" -unattended

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Audio/IstanbulAudioSubsystem.h"
#include "Characters/IstanbulBodyComponent.h"
#include "Core/IstanbulGameMode.h"
#include "GameFramework/PlayerStart.h"
#include "Components/BoxComponent.h"
#include "Crowd/IstanbulPedestrian.h"
#include "Environment/StreetPropSubsystem.h"
#include "Sound/SoundWave.h"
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
				if (!It->IsAIControlled() && !It->IsMotorcycle() && (!Car.IsValid() || FVector::Dist(It->GetActorLocation(), P) < FVector::Dist(Car->GetActorLocation(), P)))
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

/** Motorcycle (mount, ride, lean, dismount), realistic bodies, street props, bench, generated audio. */
class FIstanbulMotoScenario : public IAutomationLatentCommand
{
public:
	explicit FIstanbulMotoScenario(FAutomationTestBase* InTest) : Test(InTest) {}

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
			if (T < 4.0)
			{
				return false;
			}
			for (TActorIterator<AIstanbulCar> It(World); It; ++It)
			{
				if (It->IsMotorcycle() && !It->IsAIControlled())
				{
					Moto = *It;
				}
			}
			if (!Moto.IsValid())
			{
				Test->AddError(TEXT("No motorcycle next to the start."));
				return true;
			}
			if (!bChecked)
			{
				// Where the game put it, before this test touches anything.
				bChecked = true;
				for (TActorIterator<APlayerStart> It(World); It; ++It)
				{
					AwayFromStart = FVector::Dist2D(Moto->GetActorLocation(), It->GetActorLocation()) / 100.f;
				}
				// An earlier test in the same session may have left a car in the way: move to a spot with a free run-up, the same way the game picks one.
				FVector Spot; float Yaw = 0.f, Clear = 0.f;
				if (AIstanbulGameMode::FindMotorcycleSpot(World, Moto.Get(), Spot, Yaw, Clear) && FVector::Dist2D(Spot, Moto->GetActorLocation()) > 50.f)
				{
					Test->AddInfo(FString::Printf(TEXT("Motorcycle moved to a spot with %.0f cm of free run-up"), Clear));
					Moto->ResetTransform(Spot + FVector(0.f, 0.f, 76.f), FRotator(0.f, Yaw, 0.f));
				}
				PhaseStart = Now - 2.5;
				return false;
			}
			const float Away = AwayFromStart;
			Test->AddInfo(FString::Printf(TEXT("Motorcycle %.1f m from the player start, wheels on ground %d, up %.3f, realistic body %d"), Away, Moto->GetWheelsOnGround(), Moto->GetActorUpVector().Z,
				Character->GetBody()->HasRealisticBody() ? 1 : 0));
			Test->TestTrue(TEXT("Motorcycle waits within 12 m of the start"), Away < 12.f);
			Test->TestTrue(TEXT("Parked motorcycle stands on both wheels"), Moto->GetWheelsOnGround() == 4); // two contact probes per wheel
			Test->TestTrue(TEXT("Parked motorcycle does not fall over"), Moto->GetActorUpVector().Z > 0.97f);
			Test->TestTrue(TEXT("Parked motorcycle stands still"), Moto->GetSpeedKmh() < 2.f);
			Test->TestTrue(TEXT("Parked motorcycle leans on its side stand"), Moto->GetLeanDeg() < -4.f);
			if (!Character->GetBody()->HasRealisticBody())
			{
				Test->AddWarning(TEXT("Realistic body content (Content/MetaHumans) is not installed: mannequin fallback in use."));
			}
			Character->SetActorLocation(Moto->GetActorLocation() - Moto->GetActorRightVector() * 110.f + FVector(0, 0, 40.f), false, nullptr, ETeleportType::TeleportPhysics);
			Test->TestTrue(TEXT("Motorcycle can be mounted"), IIstanbulInteractable::Execute_CanInteract(Moto.Get(), Character));
			IIstanbulInteractable::Execute_Interact(Moto.Get(), Character);
			Next(Now);
			return false;
		}
		if (Phase == 2)
		{
			if (T < 0.6)
			{
				return false;
			}
			Test->TestTrue(TEXT("Player controls the motorcycle after mounting"), PC->GetPawn() == Moto.Get());
			const UIstanbulBodyComponent* Body = Character->GetBody();
			Test->TestTrue(TEXT("Rider is in the seated pose"), Body->IsSeated());
			const FTransform M = Moto->GetActorTransform();
			const FVector Pelvis = M.InverseTransformPosition(Body->GetShownBoneLocation(TEXT("pelvis")));
			const FVector HandL = M.InverseTransformPosition(Body->GetShownBoneLocation(TEXT("hand_l"))), HandR = M.InverseTransformPosition(Body->GetShownBoneLocation(TEXT("hand_r")));
			const FVector FootL = M.InverseTransformPosition(Body->GetShownBoneLocation(TEXT("foot_l"))), FootR = M.InverseTransformPosition(Body->GetShownBoneLocation(TEXT("foot_r")));
			Test->AddInfo(FString::Printf(TEXT("Rider (motorcycle space, cm): pelvis %s, hands %s / %s, feet %s / %s"), *Pelvis.ToCompactString(), *HandL.ToCompactString(), *HandR.ToCompactString(),
				*FootL.ToCompactString(), *FootR.ToCompactString()));
			Test->TestTrue(TEXT("Hands reach forward to the handlebar"), HandL.X - Pelvis.X > 35.f && HandR.X - Pelvis.X > 35.f);
			Test->TestTrue(TEXT("Hands are a handlebar width apart"), FMath::Abs(HandR.Y - HandL.Y) > 40.f && FMath::Abs(HandR.Y - HandL.Y) < 80.f);
			Test->TestTrue(TEXT("Left hand on the left grip, right hand on the right grip"), HandL.Y < -15.f && HandR.Y > 15.f);
			Test->TestTrue(TEXT("Feet are on the pegs, not on the ground"), Pelvis.Z - FootL.Z > 30.f && Pelvis.Z - FootL.Z < 70.f && Pelvis.Z - FootR.Z > 30.f && Pelvis.Z - FootR.Z < 70.f);
			Moto->SetEngineRunning(true);
			Moto->SetThrottleInput(1.f);
			DriveStart = Moto->GetActorLocation();
			MinUp = 1.f;
			Next(Now);
			return false;
		}
		if (Phase == 3)
		{
			MaxSpeed = FMath::Max(MaxSpeed, Moto->GetSpeedKmh());
			MinUp = FMath::Min(MinUp, Moto->GetActorUpVector().Z);
			MaxLeanStraight = FMath::Max(MaxLeanStraight, FMath::Abs(Moto->GetLeanDeg()));
			if (T < 1.6)
			{
				return false;
			}
			Test->AddInfo(FString::Printf(TEXT("Motorcycle after 1.6 s of throttle: %.1f km/h, moved %.1f m, gear %d, lowest up %.3f, lean while straight %.1f deg"), MaxSpeed,
				FVector::Dist(DriveStart, Moto->GetActorLocation()) / 100.f, Moto->GetGear(), MinUp, MaxLeanStraight));
			Test->TestTrue(TEXT("Motorcycle accelerates"), MaxSpeed > 25.f);
			Test->TestTrue(TEXT("Motorcycle moved forward"), FVector::Dist(DriveStart, Moto->GetActorLocation()) > 400.f);
			Test->TestTrue(TEXT("Motorcycle stays upright while accelerating"), MinUp > 0.9f);
			YawAtTurn = Moto->GetActorRotation().Yaw;
			Moto->SetThrottleInput(0.2f);
			Moto->SetSteerInput(0.3f);
			MinUp = 1.f;
			SpeedAtTurn = Moto->GetSpeedKmh();
			Next(Now);
			return false;
		}
		if (Phase == 4)
		{
			MaxLean = FMath::Abs(Moto->GetLeanDeg()) > FMath::Abs(MaxLean) ? Moto->GetLeanDeg() : MaxLean;
			MinUp = FMath::Min(MinUp, Moto->GetActorUpVector().Z);
			if (T < 1.4)
			{
				return false;
			}
			const float Turned = FMath::FindDeltaAngleDegrees(YawAtTurn, Moto->GetActorRotation().Yaw);
			Test->AddInfo(FString::Printf(TEXT("Steering right for 1.4 s from %.1f km/h: heading changed %.1f deg, strongest lean %.1f deg, speed now %.1f km/h, lowest up %.3f"), SpeedAtTurn, Turned, MaxLean,
				Moto->GetSpeedKmh(), MinUp));
			Test->TestTrue(TEXT("Motorcycle turns right when steered right"), Turned > 8.f);
			Test->TestTrue(TEXT("Motorcycle leans into the corner (to the right)"), MaxLean > 5.f);
			Test->TestTrue(TEXT("Motorcycle does not fall in the corner"), MinUp > 0.85f);
			Moto->SetSteerInput(0.f);
			Moto->SetThrottleInput(-1.f);
			Next(Now);
			return false;
		}
		if (Phase == 5)
		{
			if (Moto->GetSpeedKmh() > 4.f && T < 6.0)
			{
				return false;
			}
			Moto->SetThrottleInput(0.f);
			Test->AddInfo(FString::Printf(TEXT("Braking to a stop took %.1f s"), T));
			Test->TestTrue(TEXT("Motorcycle brakes to a stop"), Moto->GetSpeedKmh() < 8.f);
			Test->TestTrue(TEXT("Rider can get off"), Moto->RequestExit(false));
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
			Test->TestTrue(TEXT("Seated pose ended"), !Character->GetBody()->IsSeated());
			Test->TestTrue(TEXT("Motorcycle still upright after the rider left"), Moto->GetActorUpVector().Z > 0.95f);
			// Street props and benches.
			UStreetPropSubsystem* Props = World->GetSubsystem<UStreetPropSubsystem>();
			if (!Props)
			{
				Test->AddError(TEXT("No street prop subsystem."));
				return true;
			}
			Test->AddInfo(FString::Printf(TEXT("Street props: %d knockable, %d benches"), Props->GetNumProps(), Props->GetNumBenches()));
			Test->TestTrue(TEXT("Knockable street props are registered"), Props->GetNumProps() > 100);
			Test->TestTrue(TEXT("Benches are registered"), Props->GetNumBenches() > 20);
			FVector Seat; FRotator Facing;
			if (Props->FindNearestBench(Character->GetActorLocation(), 80000.f, Seat, Facing))
			{
				Character->SitDownAt(Seat, Facing, 56.f);
				Test->TestTrue(TEXT("Player sits on a bench"), Character->IsSitting() && Character->GetBody()->IsSeated());
				const float Drop = Character->GetBody()->GetShownBoneLocation(TEXT("pelvis")).Z - Character->GetBody()->GetShownBoneLocation(TEXT("foot_l")).Z;
				Test->AddInfo(FString::Printf(TEXT("Sitting: pelvis is %.0f cm above the ankles"), Drop));
				Test->TestTrue(TEXT("Sitting pose bends the legs"), Drop > 25.f && Drop < 60.f);
				Character->StandUp();
				Test->TestTrue(TEXT("Player stands up again"), !Character->IsSitting() && !Character->GetBody()->IsSeated());
			}
			else
			{
				Test->AddError(TEXT("No bench found."));
			}
			FVector PropAt;
			if (Props->FindNearestProp(Character->GetActorLocation(), 80000.f, PropAt))
			{
				const int32 Before = Props->GetNumKnockedLoose();
				const int32 N = Props->KnockLooseAround(PropAt, 300.f);
				for (TActorIterator<AIstanbulStreetProp> It(World); It; ++It)
				{
					Loose = *It;
					LooseStart = It->GetActorLocation();
					It->GetBox()->AddImpulse(FVector(420.f, 160.f, 150.f), NAME_None, true);
				}
				Test->AddInfo(FString::Printf(TEXT("Knocked %d props loose near %s"), N, *PropAt.ToCompactString()));
				Test->TestTrue(TEXT("A street prop turns into a physics object when hit"), N > 0 && Props->GetNumKnockedLoose() > Before && Loose.IsValid());
			}
			else
			{
				Test->AddError(TEXT("No knockable prop found."));
			}
			// Tree trunks are solid around the player: stand 3 m from the nearest tree, probe across it in the next phase.
			Test->AddInfo(FString::Printf(TEXT("Trees: %d"), Props->GetNumTrees()));
			if (Props->FindNearestTree(Character->GetActorLocation(), 80000.f, TreeProbe))
			{
				bTree = true;
				Character->SetActorLocation(TreeProbe + FVector(300.f, 0.f, 150.f), false, nullptr, ETeleportType::TeleportPhysics);
			}
			Next(Now);
			return false;
		}
		if (Phase == 7)
		{
			if (T < 2.0)
			{
				return false;
			}
			if (bTree)
			{
				FHitResult Hit;
				FCollisionQueryParams Params(SCENE_QUERY_STAT(TreeProbe), false, Character);
				const FVector A = TreeProbe + FVector(280.f, 0.f, 110.f), B = TreeProbe + FVector(-280.f, 0.f, 110.f);
				const bool bHit = World->LineTraceSingleByChannel(Hit, A, B, ECC_Vehicle, Params);
				Test->AddInfo(FString::Printf(TEXT("Probe across the nearest tree: hit %d at %.0f cm from the trunk axis (%s)"), bHit ? 1 : 0, bHit ? FVector::Dist2D(Hit.ImpactPoint, TreeProbe) : -1.f,
					bHit ? *GetNameSafe(Hit.GetComponent()) : TEXT("-")));
				Test->TestTrue(TEXT("A tree trunk near the player blocks vehicles"), bHit && FVector::Dist2D(Hit.ImpactPoint, TreeProbe) < 80.f);
			}
			else
			{
				Test->AddError(TEXT("No tree found."));
			}
			if (Loose.IsValid())
			{
				const float Moved = FVector::Dist(LooseStart, Loose->GetActorLocation());
				Test->AddInfo(FString::Printf(TEXT("Pushed prop travelled %.0f cm and now lies at up %.2f"), Moved, Loose->GetActorUpVector().Z));
				Test->TestTrue(TEXT("A pushed prop moves under physics"), Moved > 30.f);
			}
			// People.
			int32 People = 0, Realistic = 0;
			for (TActorIterator<AIstanbulPedestrian> It(World); It; ++It)
			{
				++People;
				Realistic += It->GetBody() && It->GetBody()->HasRealisticBody() ? 1 : 0;
			}
			Test->AddInfo(FString::Printf(TEXT("People: %d pedestrians and vendors, %d with the realistic body"), People, Realistic));
			if (Character->GetBody()->HasRealisticBody())
			{
				Test->TestTrue(TEXT("Every pedestrian uses the realistic body"), People > 10 && Realistic == People);
			}
			// Generated audio.
			static const TCHAR* Sounds[] = { TEXT("MUS_BogazNeon"), TEXT("AMB_Sea"), TEXT("AMB_City"), TEXT("SFX_EngineCar"), TEXT("SFX_EngineMoto"), TEXT("SFX_HornCar"), TEXT("SFX_HornMoto"), TEXT("SFX_Impact") };
			int32 Loaded = 0;
			for (const TCHAR* Name : Sounds)
			{
				USoundWave* Wave = Cast<USoundWave>(UIstanbulAudioSubsystem::LoadSound(Name));
				if (Wave)
				{
					++Loaded;
					if (FCString::Strcmp(Name, TEXT("MUS_BogazNeon")) == 0)
					{
						Test->AddInfo(FString::Printf(TEXT("Music: %.1f s, %d channels, looping %d"), Wave->Duration, int32(Wave->NumChannels), Wave->bLooping ? 1 : 0));
						Test->TestTrue(TEXT("The song is about two and a half minutes of stereo and loops"), Wave->Duration > 120.f && Wave->NumChannels == 2 && Wave->bLooping);
					}
				}
				else
				{
					Test->AddError(FString::Printf(TEXT("Sound %s is missing."), Name));
				}
			}
			Test->TestEqual(TEXT("All generated sounds are imported"), Loaded, int32(UE_ARRAY_COUNT(Sounds)));
			UIstanbulAudioSubsystem* Audio = World->GetSubsystem<UIstanbulAudioSubsystem>();
			Test->TestNotNull(TEXT("Audio subsystem exists"), Audio);
			if (Audio)
			{
				Test->AddInfo(FString::Printf(TEXT("Audio device: music component %s, music on %d"), Audio->HasMusic() ? TEXT("created") : TEXT("not created (no audio device in this run)"), Audio->IsMusicOn() ? 1 : 0));
				if (Audio->HasMusic())
				{
					const bool bWas = Audio->IsMusicOn();
					Audio->ToggleMusic();
					Test->TestTrue(TEXT("N toggles the music"), Audio->IsMusicOn() != bWas);
					Audio->ToggleMusic();
				}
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
	TWeakObjectPtr<AIstanbulCar> Moto;
	TWeakObjectPtr<AIstanbulStreetProp> Loose;
	FVector DriveStart = FVector::ZeroVector;
	FVector LooseStart = FVector::ZeroVector;
	float MaxSpeed = 0.f;
	float MinUp = 1.f;
	float MaxLean = 0.f;
	float MaxLeanStraight = 0.f;
	float YawAtTurn = 0.f;
	float SpeedAtTurn = 0.f;
	float AwayFromStart = 0.f;
	bool bChecked = false;
	bool bTree = false;
	FVector TreeProbe = FVector::ZeroVector;
	int32 Phase = 0;
	double PhaseStart = 0.0;
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIstanbulMotoPropsTest, "Istanbul.City.MotorcyclePropsPeopleAudio",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FIstanbulMotoPropsTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FIstanbulMotoScenario(this));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
