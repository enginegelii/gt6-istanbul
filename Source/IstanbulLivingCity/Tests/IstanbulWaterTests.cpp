// ISTANBUL - A LIVING CITY. Original project code.
//
// Water, swimming and motorboat automation test.
// Run (headless):  UnrealEditor-Cmd <uproject> /Game/Maps/Dev/L_WaterTest -game -nullrhi
//                  -ExecCmds="Automation RunTests Istanbul.Water" -TestExit="Automation Test Queue Empty" -unattended
// Positions match Tools/UnrealPython/create_water_map.py.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PhysicsVolume.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Marine/IstanbulBoat.h"
#include "Marine/IstanbulWaterSubsystem.h"
#include "Player/IstanbulCharacter.h"
#include "Tests/AutomationCommon.h"

namespace IstanbulWaterTests
{
	static UWorld* FindGameWorld()
	{
		if (!GEngine)
		{
			return nullptr;
		}
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if ((Context.WorldType == EWorldType::Game || Context.WorldType == EWorldType::PIE) && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	static UInputAction* LoadAction(const TCHAR* Name)
	{
		return LoadObject<UInputAction>(nullptr, *FString::Printf(TEXT("/Game/Input/Actions/%s.%s"), Name, Name));
	}
}

class FIstanbulWaterScenario : public IAutomationLatentCommand
{
public:
	explicit FIstanbulWaterScenario(FAutomationTestBase* InTest) : Test(InTest) {}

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
			World = IstanbulWaterTests::FindGameWorld();
			PC = World ? World->GetFirstPlayerController() : nullptr;
			Character = PC ? Cast<AIstanbulCharacter>(PC->GetPawn()) : nullptr;
			if (World)
			{
				for (TActorIterator<AIstanbulBoat> It(World); It; ++It) { Boat = *It; break; }
			}
			if (!Character || !Boat.IsValid())
			{
				if (T > 10.0)
				{
					Test->AddError(TEXT("Character or boat not found in L_WaterTest."));
					return true;
				}
				return false;
			}
			UIstanbulWaterSubsystem* Water = World->GetSubsystem<UIstanbulWaterSubsystem>();
			if (!Water || !Water->GetWaterSurfaceZ(FVector(5000.f, 0.f, 0.f), SurfaceZ))
			{
				Test->AddError(TEXT("Water subsystem has no water at the basin centre."));
				return true;
			}
			Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
			IA_Move = IstanbulWaterTests::LoadAction(TEXT("IA_Move"));
			IA_Jump = IstanbulWaterTests::LoadAction(TEXT("IA_Jump"));
			IA_Enter = IstanbulWaterTests::LoadAction(TEXT("IA_EnterVehicle"));
			IA_Throttle = IstanbulWaterTests::LoadAction(TEXT("IA_BoatThrottle"));
			IA_Steer = IstanbulWaterTests::LoadAction(TEXT("IA_BoatSteer"));
			IA_Engine = IstanbulWaterTests::LoadAction(TEXT("IA_ToggleEngine"));
			IA_Exit = IstanbulWaterTests::LoadAction(TEXT("IA_ExitVehicle"));
			IA_Dock = IstanbulWaterTests::LoadAction(TEXT("IA_DockInteract"));
			if (!Input || !IA_Move || !IA_Jump || !IA_Enter || !IA_Throttle || !IA_Steer || !IA_Engine || !IA_Exit || !IA_Dock)
			{
				Test->AddError(TEXT("Input subsystem or input actions missing."));
				return true;
			}
			Test->AddInfo(FString::Printf(TEXT("Water surface Z = %.1f"), SurfaceZ));
			Next();
			return false;
		}

		if (!Character || !Boat.IsValid() || !PC)
		{
			Test->AddError(TEXT("Lost character, boat or controller."));
			return true;
		}
		UCharacterMovementComponent* Move = Character->GetCharacterMovement();
		AIstanbulBoat* B = Boat.Get();

		switch (Phase)
		{
		case 1: // Boat settles and floats.
			if (T < 4.0) { return false; }
			{
				const FVector Loc = B->GetActorLocation();
				const FRotator Rot = B->GetActorRotation();
				Test->AddInfo(FString::Printf(TEXT("Boat at rest: Z %.1f (surface %.1f), pitch %.1f, roll %.1f, submerged %.2f, speed %.1f cm/s"),
					Loc.Z, SurfaceZ, Rot.Pitch, Rot.Roll, B->GetSubmergedFraction(), B->GetHullBody()->GetPhysicsLinearVelocity().Size()));
				Test->TestTrue(TEXT("Boat floats near the surface"), Loc.Z > SurfaceZ - 10.f && Loc.Z < SurfaceZ + 60.f);
				Test->TestTrue(TEXT("Boat is partly submerged"), B->GetSubmergedFraction() > 0.05f);
				Test->TestTrue(TEXT("Boat is level at rest"), FMath::Abs(Rot.Pitch) < 10.f && FMath::Abs(Rot.Roll) < 10.f);
				Test->TestTrue(TEXT("Boat is at rest"), B->GetHullBody()->GetPhysicsLinearVelocity().Size() < 60.f);
			}
			Place(FVector(2200.f, -2000.f, SurfaceZ - 40.f), 180.f);
			Next();
			return false;

		case 2: // Enters swimming in deep water.
			if (T < 2.0) { return false; }
			Test->AddInfo(FString::Printf(TEXT("Swimmer: mode %d, centre Z %.1f, physics volume %s"), (int32)Move->MovementMode.GetValue(), Character->GetActorLocation().Z, *GetNameSafe(Move->GetPhysicsVolume())));
			Test->TestTrue(TEXT("Character swims in deep water"), Character->IsSwimming());
			Test->TestTrue(TEXT("Swimmer floats with centre near the surface"),
				Character->GetActorLocation().Z > SurfaceZ - 120.f && Character->GetActorLocation().Z < SurfaceZ + 10.f);
			Next();
			return false;

		case 3: // Swim to the beach and walk out.
			Input->InjectInputForAction(IA_Move, FInputActionValue(FVector2D(0.f, 1.f)), {}, {});
			if (Move->IsMovingOnGround() && Character->GetActorLocation().Z > SurfaceZ + 20.f)
			{
				Test->AddInfo(FString::Printf(TEXT("Walked out on the beach after %.1f s at X %.0f"), T, Character->GetActorLocation().X));
				Place(FVector(1750.f, 1500.f, SurfaceZ - 40.f), 180.f);
				Next();
				return false;
			}
			if (T > 18.0)
			{
				Test->AddError(FString::Printf(TEXT("Did not leave the water at the beach (mode %d, pos %s)"), (int32)Move->MovementMode.GetValue(), *Character->GetActorLocation().ToCompactString()));
				Place(FVector(1750.f, 1500.f, SurfaceZ - 40.f), 180.f);
				Next();
			}
			return false;

		case 4: // Swim to the pier steps and climb them onto the deck.
			if (T < 1.0) { return false; }
			Input->InjectInputForAction(IA_Move, FInputActionValue(FVector2D(0.f, 1.f)), {}, {});
			if (Move->IsMovingOnGround() && Character->GetActorLocation().Z > 60.f)
			{
				Test->AddInfo(FString::Printf(TEXT("Climbed the pier steps onto the deck after %.1f s"), T));
				Place(FVector(120.f, 2800.f, SurfaceZ - 40.f), 180.f);
				Next();
				return false;
			}
			if (T > 15.0)
			{
				Test->AddError(FString::Printf(TEXT("Did not climb the pier steps (mode %d, pos %s)"), (int32)Move->MovementMode.GetValue(), *Character->GetActorLocation().ToCompactString()));
				Place(FVector(120.f, 2800.f, SurfaceZ - 40.f), 180.f);
				Next();
			}
			return false;

		case 5: // Climb out at the quay wall with the jump action (Space).
			if (T < 2.0) { return false; }
			if (!bInjected)
			{
				Test->TestTrue(TEXT("Swimming next to the quay"), Character->IsSwimming());
				Input->InjectInputForAction(IA_Jump, FInputActionValue(true), {}, {});
				bInjected = true;
				return false;
			}
			if (T < 3.5) { return false; }
			Test->AddInfo(FString::Printf(TEXT("After quay climb: Z %.1f, mode %d"), Character->GetActorLocation().Z, (int32)Move->MovementMode.GetValue()));
			Test->TestTrue(TEXT("Climbed out onto the quay"), Character->GetActorLocation().Z > 60.f && Move->IsMovingOnGround());
			B->ResetTransform(FVector(700.f, 1790.f, SurfaceZ + 20.f), FRotator::ZeroRotator);
			Place(FVector(700.f, 1580.f, 100.f), 90.f);
			Next();
			return false;

		case 6: // Board with F (IA_EnterVehicle) from the pier.
			if (T < 2.0) { return false; }
			if (!bInjected)
			{
				Input->InjectInputForAction(IA_Enter, FInputActionValue(true), {}, {});
				bInjected = true;
				return false;
			}
			if (T < 3.0) { return false; }
			Test->TestTrue(TEXT("Controller possesses the boat"), PC->GetPawn() == B);
			Test->TestTrue(TEXT("Boat has the character as driver"), B->GetDriver() == Character);
			Test->TestTrue(TEXT("Character is attached to the boat"), Character->GetAttachParentActor() == B);
			if (PC->GetPawn() != B)
			{
				return true;
			}
			Next();
			return false;

		case 7: // Start the engine (R) and open the throttle (W) for 5 s.
			if (!bInjected)
			{
				Input->InjectInputForAction(IA_Engine, FInputActionValue(true), {}, {});
				bInjected = true;
				return false;
			}
			if (StartLocation.IsZero())
			{
				Test->TestTrue(TEXT("Engine running after R"), B->IsEngineRunning());
				StartLocation = B->GetActorLocation();
				StartYaw = B->GetActorRotation().Yaw;
			}
			Input->InjectInputForAction(IA_Throttle, FInputActionValue(1.f), {}, {});
			if (T < 5.0) { return false; }
			{
				const FVector Delta = B->GetActorLocation() - StartLocation;
				Test->AddInfo(FString::Printf(TEXT("Throttle 5 s: moved %.0f cm forward (X), speed %.1f kn, lever %.2f, Z %.1f, pitch %.1f"),
					Delta.X, B->GetSpeedKnots(), B->GetThrottleLever(), B->GetActorLocation().Z, B->GetActorRotation().Pitch));
				Test->TestTrue(TEXT("Boat moved forward > 6 m under throttle"), Delta.X > 600.f);
				Test->TestTrue(TEXT("Throttle lever reached > 0.9"), B->GetThrottleLever() > 0.9f);
				Test->TestTrue(TEXT("Boat stays on the surface while moving"), B->GetActorLocation().Z > SurfaceZ - 15.f && B->GetActorLocation().Z < SurfaceZ + 80.f);
			}
			StartYaw = B->GetActorRotation().Yaw;
			Next();
			return false;

		case 8: // Steer right (D) for 3 s.
			Input->InjectInputForAction(IA_Steer, FInputActionValue(1.f), {}, {});
			if (T < 3.0) { return false; }
			{
				const float YawDelta = FRotator::NormalizeAxis(B->GetActorRotation().Yaw - StartYaw);
				Test->AddInfo(FString::Printf(TEXT("Steer right 3 s: yaw change %.1f deg, roll %.1f"), YawDelta, B->GetActorRotation().Roll));
				Test->TestTrue(TEXT("Boat turned right > 15 deg"), YawDelta > 15.f);
			}
			B->ResetTransform(FVector(5000.f, -1500.f, SurfaceZ + 20.f), FRotator::ZeroRotator);
			Next();
			return false;

		case 9: // Open water: dock-only exit must fail, F exit puts the character in the water.
			if (T < 1.5) { return false; }
			if (!bInjected)
			{
				Test->TestFalse(TEXT("Dock exit refused far from any dock"), B->RequestExit(true));
				Input->InjectInputForAction(IA_Exit, FInputActionValue(true), {}, {});
				bInjected = true;
				return false;
			}
			if (T < 4.0) { return false; }
			Test->TestTrue(TEXT("Controller possesses the character after F"), PC->GetPawn() == Character);
			Test->TestNull(TEXT("Character detached"), Character->GetAttachParentActor());
			Test->TestTrue(TEXT("Character swims after leaving the boat in open water"), Character->IsSwimming());
			Test->TestFalse(TEXT("Character does not overlap the hull"),
				Character->GetActorLocation().Equals(B->GetActorLocation(), 120.f));
			IIstanbulInteractable::Execute_Interact(B, Character); // re-board from the water
			B->ResetTransform(FVector(700.f, 1790.f, SurfaceZ + 20.f), FRotator::ZeroRotator);
			Next();
			return false;

		case 10: // Next to the pier: E (dock interaction) lands the character on the deck.
			if (T < 2.0) { return false; }
			if (!bInjected)
			{
				Test->TestTrue(TEXT("Re-boarded from the water"), PC->GetPawn() == B);
				Input->InjectInputForAction(IA_Dock, FInputActionValue(true), {}, {});
				bInjected = true;
				return false;
			}
			if (T < 4.0) { return false; }
			Test->AddInfo(FString::Printf(TEXT("Dock exit: pos %s, mode %d"), *Character->GetActorLocation().ToCompactString(), (int32)Move->MovementMode.GetValue()));
			Test->TestTrue(TEXT("Controller possesses the character after E"), PC->GetPawn() == Character);
			Test->TestTrue(TEXT("Character stands on the pier deck"), Character->GetActorLocation().Z > 60.f && Move->IsMovingOnGround());
			Test->TestTrue(TEXT("Character is on the pier footprint"),
				Character->GetActorLocation().Y > 1350.f && Character->GetActorLocation().Y < 1650.f);
			return true;

		default:
			return true;
		}
	}

private:
	void Next()
	{
		++Phase;
		PhaseStart = FPlatformTime::Seconds();
		bInjected = false;
	}

	void Place(const FVector& Location, float Yaw)
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
		Character->SetActorLocationAndRotation(Location, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		Character->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		PC->SetControlRotation(FRotator(0.f, Yaw, 0.f));
	}

	FAutomationTestBase* Test;
	int32 Phase = 0;
	double PhaseStart = 0.0;
	bool bInjected = false;
	float SurfaceZ = 0.f;
	FVector StartLocation = FVector::ZeroVector;
	float StartYaw = 0.f;
	UWorld* World = nullptr;
	APlayerController* PC = nullptr;
	AIstanbulCharacter* Character = nullptr;
	TWeakObjectPtr<AIstanbulBoat> Boat;
	UEnhancedInputLocalPlayerSubsystem* Input = nullptr;
	UInputAction* IA_Move = nullptr;
	UInputAction* IA_Jump = nullptr;
	UInputAction* IA_Enter = nullptr;
	UInputAction* IA_Throttle = nullptr;
	UInputAction* IA_Steer = nullptr;
	UInputAction* IA_Engine = nullptr;
	UInputAction* IA_Exit = nullptr;
	UInputAction* IA_Dock = nullptr;
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIstanbulWaterBoatTest, "Istanbul.Water.SwimAndBoat",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FIstanbulWaterBoatTest::RunTest(const FString& Parameters)
{
	UWorld* World = IstanbulWaterTests::FindGameWorld();
	const FString CurrentMap = World ? World->GetOutermost()->GetName() : FString();
	if (!CurrentMap.EndsWith(TEXT("L_WaterTest")))
	{
		AddError(FString::Printf(TEXT("Run this test with the game started on /Game/Maps/Dev/L_WaterTest (current: '%s')."), *CurrentMap));
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FIstanbulWaterScenario(this));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
