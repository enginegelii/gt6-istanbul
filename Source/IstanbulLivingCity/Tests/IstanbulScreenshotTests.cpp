// ISTANBUL - A LIVING CITY. Original project code.
//
// Captures real rendered screenshots of the current map from a few fixed viewpoints, for visual review.
// Needs rendering (not -nullrhi). Run off-screen so it does not take over the desktop:
//   UnrealEditor-Cmd <uproject> /Game/Maps/Dev/<Map> -game -RenderOffscreen -ResX=1600 -ResY=900 -unattended
//       -ExecCmds="Automation RunTests Istanbul.Visual.Screenshots" -TestExit="Automation Test Queue Empty"
// Output: <Project>/Documentation/Screenshots/<Map>_<View>.png

#include "ShaderCompiler.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraActor.h"
#include "Characters/IstanbulBodyComponent.h"
#include "Components/BoxComponent.h"
#include "Crowd/IstanbulPedestrian.h"
#include "Environment/StreetPropSubsystem.h"
#include "Interaction/IstanbulInteractable.h"
#include "Player/IstanbulCharacter.h"
#include "Vehicles/IstanbulCar.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Tests/AutomationCommon.h"
#include "UnrealClient.h"

namespace IstanbulScreenshotTests
{
	struct FView
	{
		FString Name;
		FVector Location;
		FRotator Rotation;
		float Fov = 70.f;
		double Settle = 4.0; // let Lumen / streaming / auto exposure settle
	};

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

	// Fixed viewpoints per map. Positions match the generator scripts in Tools/UnrealPython.
	static TArray<FView> ViewsForMap(const FString& Map)
	{
		TArray<FView> Views;
		if (Map.EndsWith(TEXT("L_CharacterTest")))
		{
			Views.Add({ TEXT("Overview"), FVector(-3000.f, -4500.f, 2000.f), FRotator(-15.f, 40.f, 0.f) });
			Views.Add({ TEXT("Stairs"), FVector(300.f, 700.f, 450.f), FRotator(-20.f, 40.f, 0.f) });
		}
		else if (Map.EndsWith(TEXT("L_WaterTest")))
		{
			Views.Add({ TEXT("Overview"), FVector(-2500.f, -2500.f, 1800.f), FRotator(-25.f, 35.f, 0.f) });
			Views.Add({ TEXT("PierAndBoat"), FVector(-300.f, 2600.f, 450.f), FRotator(-15.f, -20.f, 0.f) });
			Views.Add({ TEXT("WaterLevel"), FVector(3000.f, 800.f, 60.f), FRotator(-2.f, 160.f, 0.f) });
		}
		return Views;
	}
}

class FIstanbulScreenshotCommand : public IAutomationLatentCommand
{
public:
	FIstanbulScreenshotCommand(FAutomationTestBase* InTest, const FString& InMap) : Test(InTest), Map(InMap) {}

	virtual bool Update() override
	{
		const double Now = FPlatformTime::Seconds();
		if (Start == 0.0)
		{
			Start = Now;
			World = IstanbulScreenshotTests::FindGameWorld();
			PC = World ? World->GetFirstPlayerController() : nullptr;
			if (!PC)
			{
				Test->AddError(TEXT("No player controller."));
				return true;
			}
			Views = IstanbulScreenshotTests::ViewsForMap(Map);
			// Maps may carry their own screenshot cameras (tag "IstanbulShot", second tag = view name).
			for (TActorIterator<ACameraActor> It(World); It; ++It)
			{
				if (It->Tags.Contains(TEXT("IstanbulShot")) && It->Tags.Num() > 1)
				{
					Views.Add({ It->Tags[1].ToString(), It->GetActorLocation(), It->GetActorRotation(), It->GetCameraComponent()->FieldOfView });
				}
			}
			Views.Insert({ TEXT("Player"), FVector::ZeroVector, FRotator::ZeroRotator }, 0);
			if (Map.Contains(TEXT("L_Istanbul")))
			{
				// Staged close-ups around the player (see StageScenario).
				for (const TCHAR* Name : { TEXT("Sc_PlayerFront"), TEXT("Sc_PlayerFace"), TEXT("Sc_Vendor"), TEXT("Sc_People"), TEXT("Sc_Moto"), TEXT("Sc_MotoWheel"), TEXT("Sc_MotoRide"), TEXT("Sc_MotoRideSide"),
					TEXT("Sc_MotoRideBack"), TEXT("Sc_MotoTurn"), TEXT("Sc_Sit"), TEXT("Sc_SitSide"), TEXT("Sc_Knock") })
				{
					Views.Add({ Name, FVector::ZeroVector, FRotator::ZeroRotator, 50.f, FCString::Strcmp(Name, TEXT("Sc_MotoTurn")) == 0 ? 2.6 : 4.0 });
				}
			}
			// Optional filter: -IstShots=Start,Aerial
			FString Filter;
			if (FParse::Value(FCommandLine::Get(), TEXT("IstShots="), Filter, false))
			{
				TArray<FString> Names;
				Filter.ParseIntoArray(Names, TEXT(","));
				Views.RemoveAll([&Names](const IstanbulScreenshotTests::FView& V) { return !Names.Contains(V.Name); });
				if (Views.IsEmpty())
				{
					Test->AddError(TEXT("IstShots matched no view."));
					return true;
				}
			}
			OutDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Documentation/Screenshots"));
			IFileManager::Get().MakeDirectory(*OutDir, true);
			BeginView();
		}

		// First run on a new map: wait for shaders (and meshes that are still being built) before taking pictures.
		if (!bRequested && Now - Start < 900.0 && GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs() > 0)
		{
			ViewStart = Now;
			return false;
		}
		const double T = Now - ViewStart;
		const double SettleSeconds = Views[Index].Settle;
		if (!bRequested && T > SettleSeconds)
		{
			const FString Short = FPackageName::GetShortName(Map);
			const FString File = OutDir / FString::Printf(TEXT("%s_%s.png"), *Short, *Views[Index].Name);
			FScreenshotRequest::RequestScreenshot(File, false, false);
			Test->AddInfo(FString::Printf(TEXT("Screenshot requested: %s"), *File));
			if (const AIstanbulCharacter* Character = FindCharacter())
			{
				extern ENGINE_API float GAverageMS;
				UE_LOG(LogTemp, Display, TEXT("ILC_PERF %s: %.1f ms per frame (offscreen 1600x900, editor build)"), *Views[Index].Name, GAverageMS);
			}
			bRequested = true;
		}
		if (bRequested && T > SettleSeconds + 1.5)
		{
			++Index;
			if (Index >= Views.Num())
			{
				return true;
			}
			BeginView();
		}
		return false;
	}

private:
	void BeginView()
	{
		ViewStart = FPlatformTime::Seconds();
		bRequested = false;
		const IstanbulScreenshotTests::FView& View = Views[Index];
		if (View.Name == TEXT("Player"))
		{
			PC->SetViewTarget(PC->GetPawn());
			return;
		}
		if (!Camera.IsValid())
		{
			Camera = World->SpawnActor<ACameraActor>(View.Location, View.Rotation);
			Camera->GetCameraComponent()->bConstrainAspectRatio = false;
		}
		if (View.Name.StartsWith(TEXT("Sc_")))
		{
			FVector From, At;
			if (!StageScenario(View.Name, From, At))
			{
				return; // the scenario uses the player's own camera
			}
			Camera->SetActorLocationAndRotation(From, (At - From).Rotation());
			Camera->GetCameraComponent()->SetFieldOfView(View.Fov);
			PC->SetViewTarget(Camera.Get());
			return;
		}
		Camera->SetActorLocationAndRotation(View.Location, View.Rotation);
		Camera->GetCameraComponent()->SetFieldOfView(View.Fov);
		PC->SetViewTarget(Camera.Get());
	}

	AIstanbulCar* FindMoto() const
	{
		for (TActorIterator<AIstanbulCar> It(World); It; ++It)
		{
			if (It->IsMotorcycle())
			{
				return *It;
			}
		}
		return nullptr;
	}

	AIstanbulCharacter* FindCharacter() const
	{
		for (TActorIterator<AIstanbulCharacter> It(World); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	/** Puts the player into the situation a "Sc_*" view shows. Returns false when the player's own camera should be used. */
	bool StageScenario(const FString& Name, FVector& From, FVector& At)
	{
		AIstanbulCharacter* Character = FindCharacter();
		AIstanbulCar* Moto = FindMoto();
		if (!Character)
		{
			Test->AddError(TEXT("No player character."));
			From = FVector(0, 0, 500); At = FVector::ZeroVector;
			return true;
		}
		const bool bRiding = Name.StartsWith(TEXT("Sc_MotoRide")) || Name == TEXT("Sc_MotoTurn");
		if (!bRiding && Character->GetCurrentVehicle() && Moto)
		{
			Moto->SetThrottleInput(0.f);
			Moto->SetSteerInput(0.f);
			Moto->ResetTransform(Moto->GetActorLocation(), FRotator(0.f, Moto->GetActorRotation().Yaw, 0.f));
			Moto->RequestExit(false);
		}
		if (!Name.StartsWith(TEXT("Sc_Sit")) && Character->IsSitting())
		{
			Character->StandUp();
		}
		const FVector P = Character->GetActorLocation();
		const FVector F = Character->GetActorForwardVector(), R = Character->GetActorRightVector(), U = FVector::UpVector;
		if (Name == TEXT("Sc_PlayerFront"))
		{
			From = P + F * 260.f + R * 90.f + U * 30.f; At = P + U * 5.f;
		}
		else if (Name == TEXT("Sc_PlayerFace"))
		{
			From = P + F * 85.f + R * 28.f + U * 70.f; At = P + U * 66.f;
		}
		else if (Name == TEXT("Sc_Vendor"))
		{
			AIstanbulPedestrian* Best = nullptr;
			for (TActorIterator<AIstanbulPedestrian> It(World); It; ++It)
			{
				if (It->bStationary && (!Best || FVector::DistSquared(It->GetActorLocation(), P) < FVector::DistSquared(Best->GetActorLocation(), P)))
				{
					Best = *It;
				}
			}
			if (!Best) { From = P + F * 300.f; At = P; return true; }
			const FVector V = Best->GetActorLocation();
			From = V + Best->GetActorForwardVector() * 150.f - Best->GetActorRightVector() * 230.f + U * 45.f; At = V + U * 25.f;
		}
		else if (Name == TEXT("Sc_People"))
		{
			// The nearest walker, seen from where they will be in a few seconds.
			AIstanbulPedestrian* Best = nullptr;
			for (TActorIterator<AIstanbulPedestrian> It(World); It; ++It)
			{
				if (!It->bStationary && It->GetVelocity().SizeSquared() > 400.f && (!Best || FVector::DistSquared(It->GetActorLocation(), P) < FVector::DistSquared(Best->GetActorLocation(), P)))
				{
					Best = *It;
				}
			}
			if (!Best) { From = P + F * 300.f; At = P; return true; }
			const FVector V = Best->GetActorLocation();
			const FVector Dir = Best->GetVelocity().GetSafeNormal2D();
			From = V + Dir * 700.f + FVector::CrossProduct(U, Dir) * 70.f + U * 55.f; At = V + Dir * 350.f + U * 40.f;
		}
		else if (Name == TEXT("Sc_Moto") || Name == TEXT("Sc_MotoWheel") || bRiding)
		{
			if (!Moto)
			{
				Test->AddError(TEXT("No motorcycle on the map."));
				From = P + F * 300.f; At = P;
				return true;
			}
			if (bRiding && !Moto->GetDriver())
			{
				IIstanbulInteractable::Execute_Interact(Moto, Character);
				Test->AddInfo(FString::Printf(TEXT("Mounted motorcycle: driver %s"), Moto->GetDriver() ? TEXT("yes") : TEXT("no")));
			}
			const FVector M = Moto->GetActorLocation();
			const FVector MF = Moto->GetActorForwardVector(), MR = Moto->GetActorRightVector();
			if (Name == TEXT("Sc_MotoTurn"))
			{
				Moto->SetThrottleInput(0.55f);
				Moto->SetSteerInput(0.4f);
				PC->SetViewTarget(Moto);
				return false;
			}
			Moto->SetThrottleInput(0.f);
			Moto->SetSteerInput(0.f);
			if (Name == TEXT("Sc_MotoWheel")) { From = M + MF * 170.f + MR * 150.f - U * 20.f; At = M + MF * 45.f - U * 25.f; }
			else if (Name == TEXT("Sc_MotoRideSide")) { From = M + MR * 330.f + U * 25.f; At = M + U * 20.f; }
			else if (Name == TEXT("Sc_MotoRideBack")) { From = M - MF * 300.f - MR * 170.f + U * 70.f; At = M + U * 30.f; }
			else { From = M + MF * 250.f + MR * 230.f + U * 55.f; At = M + U * 15.f; }
		}
		else if (Name.StartsWith(TEXT("Sc_Sit")))
		{
			UStreetPropSubsystem* Props = World->GetSubsystem<UStreetPropSubsystem>();
			FVector Seat; FRotator Facing;
			if (!Character->IsSitting())
			{
				if (!Props || !Props->FindNearestBench(P, 60000.f, Seat, Facing))
				{
					Test->AddError(TEXT("No bench found."));
					From = P + F * 300.f; At = P;
					return true;
				}
				Character->SitDownAt(Seat, Facing, 56.f);
			}
			Seat = Character->GetActorLocation();
			const FVector SF = Character->GetActorForwardVector(), SR = Character->GetActorRightVector();
			if (Name == TEXT("Sc_SitSide")) { From = Seat + SR * 300.f + SF * 40.f + U * 20.f; At = Seat + U * 5.f; }
			else { From = Seat + SF * 290.f + SR * 140.f + U * 45.f; At = Seat + U * 5.f; }
		}
		else if (Name == TEXT("Sc_Knock"))
		{
			UStreetPropSubsystem* Props = World->GetSubsystem<UStreetPropSubsystem>();
			FVector L;
			if (!Props || !Props->FindNearestProp(P, 60000.f, L))
			{
				Test->AddError(TEXT("No knockable prop found."));
				From = P + F * 300.f; At = P;
				return true;
			}
			const int32 N = Props->KnockLooseAround(L, 500.f);
			int32 Pushed = 0;
			for (TActorIterator<AIstanbulStreetProp> It(World); It; ++It)
			{
				It->GetBox()->AddImpulse(FVector(380.f, 240.f, 120.f), NAME_None, true);
				++Pushed;
			}
			Test->AddInfo(FString::Printf(TEXT("Knocked %d props loose, pushed %d"), N, Pushed));
			From = L + FVector(520.f, -380.f, 190.f); At = L + FVector(120.f, 80.f, 30.f);
		}
		return true;
	}

	FAutomationTestBase* Test;
	FString Map;
	FString OutDir;
	TArray<IstanbulScreenshotTests::FView> Views;
	int32 Index = 0;
	double Start = 0.0;
	double ViewStart = 0.0;
	bool bRequested = false;
	UWorld* World = nullptr;
	APlayerController* PC = nullptr;
	TWeakObjectPtr<ACameraActor> Camera;
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIstanbulScreenshotTest, "Istanbul.Visual.Screenshots",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FIstanbulScreenshotTest::RunTest(const FString& Parameters)
{
	UWorld* World = IstanbulScreenshotTests::FindGameWorld();
	if (!World)
	{
		AddError(TEXT("No game world."));
		return false;
	}
	if (FApp::CanEverRender() == false)
	{
		AddWarning(TEXT("Rendering is disabled (-nullrhi); no screenshots taken."));
		return true;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FIstanbulScreenshotCommand(this, World->GetOutermost()->GetName()));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
