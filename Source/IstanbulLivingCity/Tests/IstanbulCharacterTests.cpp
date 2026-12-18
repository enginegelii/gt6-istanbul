// ISTANBUL - A LIVING CITY. Original project code.
//
// Gameplay automation tests for the on-foot character.
// Run (headless):  UnrealEditor-Cmd <uproject> /Game/Maps/Dev/L_CharacterTest -game -nullrhi
//                  -ExecCmds="Automation RunTests Istanbul.Character" -TestExit="Automation Test Queue Empty" -unattended

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraComponent.h"
#include "Camera/CameraModeComponent.h"
#include "Core/IstanbulGameMode.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Interaction/InteractionComponent.h"
#include "Interaction/IstanbulTestLamp.h"
#include "Player/IstanbulCharacter.h"
#include "Tests/AutomationCommon.h"

namespace IstanbulTests
{
	static const TCHAR* TestMap = TEXT("/Game/Maps/Dev/L_CharacterTest");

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

	static AIstanbulCharacter* FindPlayerCharacter(UWorld* World)
	{
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		return PC ? Cast<AIstanbulCharacter>(PC->GetPawn()) : nullptr;
	}
}

/**
 * Multi-phase latent check driven frame by frame:
 *  0 spawn & setup   1 move via injected Enhanced Input   2 sprint   3 jump
 *  4 camera toggle   5 interaction with test lamp
 */
class FIstanbulCharacterScenario : public IAutomationLatentCommand
{
public:
	explicit FIstanbulCharacterScenario(FAutomationTestBase* InTest) : Test(InTest) {}

	virtual bool Update() override
	{
		UWorld* World = IstanbulTests::FindGameWorld();
		AIstanbulCharacter* Character = IstanbulTests::FindPlayerCharacter(World);
		const double Now = FPlatformTime::Seconds();

		if (Phase == 0)
		{
			if (!Character)
			{
				if (StartTime == 0.0) { StartTime = Now; }
				if (Now - StartTime > 10.0)
				{
					Test->AddError(TEXT("No AIstanbulCharacter possessed by the first player controller."));
					return true;
				}
				return false;
			}

			Test->TestTrue(TEXT("Game mode is AIstanbulGameMode"), World->GetAuthGameMode() && World->GetAuthGameMode()->IsA<AIstanbulGameMode>());
			Test->TestNotNull(TEXT("Character has a skeletal mesh"), Character->GetMesh()->GetSkeletalMeshAsset());

			APlayerController* PC = Cast<APlayerController>(Character->GetController());
			UEnhancedInputLocalPlayerSubsystem* Subsystem = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
			Test->TestNotNull(TEXT("Enhanced Input subsystem"), Subsystem);
			UInputMappingContext* Context = Character->GetOnFootMappingContext();
			Test->TestNotNull(TEXT("IMC_OnFoot loaded"), Context);
			if (Subsystem && Context)
			{
				Test->TestTrue(TEXT("IMC_OnFoot is active"), Subsystem->HasMappingContext(Context));
				auto HasKey = [Context](const TCHAR* ActionName, const FKey& Key)
				{
					for (const FEnhancedActionKeyMapping& M : Context->GetMappings())
					{
						if (M.Action && M.Action->GetName() == ActionName && M.Key == Key) { return true; }
					}
					return false;
				};
				Test->TestTrue(TEXT("W -> IA_Move"), HasKey(TEXT("IA_Move"), EKeys::W));
				Test->TestTrue(TEXT("A -> IA_Move"), HasKey(TEXT("IA_Move"), EKeys::A));
				Test->TestTrue(TEXT("LeftShift -> IA_Sprint"), HasKey(TEXT("IA_Sprint"), EKeys::LeftShift));
				Test->TestTrue(TEXT("SpaceBar -> IA_Jump"), HasKey(TEXT("IA_Jump"), EKeys::SpaceBar));
				Test->TestTrue(TEXT("LeftControl -> IA_Crouch"), HasKey(TEXT("IA_Crouch"), EKeys::LeftControl));
				Test->TestTrue(TEXT("E -> IA_Interact"), HasKey(TEXT("IA_Interact"), EKeys::E));
				Test->TestTrue(TEXT("V -> IA_ToggleCamera"), HasKey(TEXT("IA_ToggleCamera"), EKeys::V));
				Test->TestTrue(TEXT("C -> IA_LookBehind"), HasKey(TEXT("IA_LookBehind"), EKeys::C));
				Test->TestTrue(TEXT("Mouse2D -> IA_Look"), HasKey(TEXT("IA_Look"), EKeys::Mouse2D));
			}
			MoveAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
			Test->TestNotNull(TEXT("IA_Move loaded"), MoveAction.Get());
			if (!Subsystem || !MoveAction.IsValid())
			{
				return true;
			}
			InputSubsystem = Subsystem;

			// Face +X so "forward" is deterministic, then wait until grounded.
			PC->SetControlRotation(FRotator::ZeroRotator);
			StartLocation = Character->GetActorLocation();
			Phase = 1;
			PhaseStart = Now;
			return false;
		}

		if (!Character)
		{
			Test->AddError(TEXT("Character disappeared during the test."));
			return true;
		}

		UCharacterMovementComponent* Move = Character->GetCharacterMovement();

		if (Phase == 1) // Move forward through the real Enhanced Input action -> binding path.
		{
			InputSubsystem->InjectInputForAction(MoveAction.Get(), FInputActionValue(FVector2D(0.f, 1.f)), {}, {});
			if (Now - PhaseStart >= 1.5)
			{
				const FVector Delta = Character->GetActorLocation() - StartLocation;
				Test->AddInfo(FString::Printf(TEXT("Moved %.1f cm (X %.1f) in 1.5 s, speed %.1f cm/s"), Delta.Size2D(), Delta.X, Character->GetVelocity().Size2D()));
				Test->TestTrue(TEXT("Character moved forward > 150 cm from injected IA_Move"), Delta.X > 150.f);
				Test->TestTrue(TEXT("Run speed within limit"), Character->GetVelocity().Size2D() <= Character->RunSpeed + 5.f);
				Character->SetSprinting(true);
				Phase = 2;
				PhaseStart = Now;
			}
			return false;
		}

		if (Phase == 2) // Sprint.
		{
			InputSubsystem->InjectInputForAction(MoveAction.Get(), FInputActionValue(FVector2D(0.f, 1.f)), {}, {});
			if (Now - PhaseStart >= 1.0)
			{
				const float Speed = Character->GetVelocity().Size2D();
				Test->AddInfo(FString::Printf(TEXT("Sprint speed %.1f cm/s"), Speed));
				Test->TestTrue(TEXT("Sprint is faster than run"), Speed > Character->RunSpeed + 50.f);
				Character->SetSprinting(false);
				Phase = 3;
				PhaseStart = Now;
				JumpStartZ = Character->GetActorLocation().Z;
				MaxZ = JumpStartZ;
				Character->Jump();
			}
			return false;
		}

		if (Phase == 3) // Jump.
		{
			MaxZ = FMath::Max(MaxZ, Character->GetActorLocation().Z);
			if (Now - PhaseStart >= 1.5)
			{
				Character->StopJumping();
				Test->AddInfo(FString::Printf(TEXT("Jump apex %.1f cm"), MaxZ - JumpStartZ));
				Test->TestTrue(TEXT("Jump rose > 25 cm"), MaxZ - JumpStartZ > 25.f);
				Test->TestTrue(TEXT("Landed again"), Move->IsMovingOnGround());
				Phase = 4;
				PhaseStart = Now;
			}
			return false;
		}

		if (Phase == 4) // Camera toggle.
		{
			UCameraModeComponent* Cam = Character->GetCameraMode();
			Test->TestEqual(TEXT("Starts in third person"), Cam->GetMode(), EIstanbulCameraMode::ThirdPerson);
			Test->TestTrue(TEXT("Third-person camera active"), Character->GetThirdPersonCamera()->IsActive());
			Character->ToggleCameraMode();
			Test->TestEqual(TEXT("Switched to first person"), Cam->GetMode(), EIstanbulCameraMode::FirstPerson);
			Test->TestTrue(TEXT("First-person camera active"), Character->GetFirstPersonCamera()->IsActive());
			Test->TestFalse(TEXT("Third-person camera inactive"), Character->GetThirdPersonCamera()->IsActive());
			Test->TestTrue(TEXT("Body follows view yaw in first person"), Character->bUseControllerRotationYaw);
			Character->ToggleCameraMode();
			Test->TestEqual(TEXT("Back to third person"), Cam->GetMode(), EIstanbulCameraMode::ThirdPerson);
			Phase = 5;
			PhaseStart = Now;
			return false;
		}

		if (Phase == 5) // Interaction with the test lamp.
		{
			AIstanbulTestLamp* Lamp = nullptr;
			for (TActorIterator<AIstanbulTestLamp> It(World); It; ++It) { Lamp = *It; break; }
			if (!Lamp)
			{
				Test->AddError(TEXT("No AIstanbulTestLamp in the test map."));
				return true;
			}
			const FVector LampLoc = Lamp->GetActorLocation();
			const FVector Stand = FVector(LampLoc.X - 120.f, LampLoc.Y, Character->GetActorLocation().Z);
			Character->TeleportTo(FVector(Stand.X, Stand.Y, LampLoc.Z + 20.f), FRotator::ZeroRotator);
			if (APlayerController* PC = Cast<APlayerController>(Character->GetController()))
			{
				PC->SetControlRotation(FRotator::ZeroRotator);
			}
			const bool bWasOn = Lamp->IsLampOn();
			const bool bTriggered = Character->GetInteraction()->TryInteract();
			Test->TestTrue(TEXT("Interaction triggered on lamp"), bTriggered);
			Test->TestNotEqual(TEXT("Lamp state toggled"), Lamp->IsLampOn(), bWasOn);
			Test->TestFalse(TEXT("Prompt is shown for focused lamp"), Character->GetInteraction()->GetFocusPrompt().IsEmpty());
			Phase = 6;
			CaseIndex = -1;
			return false;
		}

		if (Phase == 6) // Slope and stair traversal (positions match Tools/UnrealPython/create_test_map.py).
		{
			struct FTraversalCase { const TCHAR* Name; FVector Start; double Duration; float MinRise; float MaxRise; };
			static const FTraversalCase Cases[] = {
				{ TEXT("Ramp 20 deg (36 %)"),        FVector(850.f, -1150.f, 100.f), 3.5, 300.f, 1000.f },
				{ TEXT("Ramp 40 deg"),                FVector(850.f, -250.f, 100.f),  4.0, 500.f, 1000.f },
				{ TEXT("Regular stairs 17x29 cm"),    FVector(850.f, 1100.f, 100.f),  3.0, 250.f, 1000.f },
				{ TEXT("Steep stairs 19x26 cm"),      FVector(850.f, 1600.f, 100.f),  3.0, 350.f, 1000.f },
				{ TEXT("Unwalkable 55 deg slope"),    FVector(850.f, 200.f, 100.f),   3.0, -1000.f, 100.f },
			};

			if (CaseIndex >= 0 && Now - PhaseStart < Cases[CaseIndex].Duration)
			{
				InputSubsystem->InjectInputForAction(MoveAction.Get(), FInputActionValue(FVector2D(0.f, 1.f)), {}, {});
				MaxZ = FMath::Max(MaxZ, Character->GetActorLocation().Z);
				return false;
			}

			if (CaseIndex >= 0)
			{
				const FTraversalCase& Done = Cases[CaseIndex];
				const float Rise = MaxZ - JumpStartZ;
				Test->AddInfo(FString::Printf(TEXT("%s: max rise %.1f cm"), Done.Name, Rise));
				Test->TestTrue(FString::Printf(TEXT("%s: rise within [%.0f, %.0f]"), Done.Name, Done.MinRise, Done.MaxRise), Rise >= Done.MinRise && Rise <= Done.MaxRise);
			}

			++CaseIndex;
			if (CaseIndex >= UE_ARRAY_COUNT(Cases))
			{
				return true;
			}

			Character->GetCharacterMovement()->StopMovementImmediately();
			Character->TeleportTo(Cases[CaseIndex].Start, FRotator::ZeroRotator);
			if (APlayerController* PC = Cast<APlayerController>(Character->GetController()))
			{
				PC->SetControlRotation(FRotator::ZeroRotator);
			}
			JumpStartZ = Cases[CaseIndex].Start.Z;
			MaxZ = JumpStartZ;
			PhaseStart = Now;
			return false;
		}

		return true;
	}

private:
	FAutomationTestBase* Test;
	int32 Phase = 0;
	int32 CaseIndex = -1;
	double StartTime = 0.0;
	double PhaseStart = 0.0;
	FVector StartLocation = FVector::ZeroVector;
	float JumpStartZ = 0.f;
	float MaxZ = 0.f;
	TWeakObjectPtr<UInputAction> MoveAction;
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = nullptr;
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIstanbulCharacterGameplayTest, "Istanbul.Character.Gameplay",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FIstanbulCharacterGameplayTest::RunTest(const FString& Parameters)
{
	UWorld* World = IstanbulTests::FindGameWorld();
	const FString CurrentMap = World ? World->GetOutermost()->GetName() : FString();
	if (!CurrentMap.EndsWith(TEXT("L_CharacterTest")))
	{
		AddError(FString::Printf(TEXT("Run this test with the game started on %s (current: '%s')."), IstanbulTests::TestMap, *CurrentMap));
		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FIstanbulCharacterScenario(this));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
