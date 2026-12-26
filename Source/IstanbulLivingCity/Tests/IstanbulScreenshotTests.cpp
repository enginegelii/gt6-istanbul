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
		if (!bRequested && T > SettleSeconds)
		{
			const FString Short = FPackageName::GetShortName(Map);
			const FString File = OutDir / FString::Printf(TEXT("%s_%s.png"), *Short, *Views[Index].Name);
			FScreenshotRequest::RequestScreenshot(File, false, false);
			Test->AddInfo(FString::Printf(TEXT("Screenshot requested: %s"), *File));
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
		Camera->SetActorLocationAndRotation(View.Location, View.Rotation);
		Camera->GetCameraComponent()->SetFieldOfView(View.Fov);
		PC->SetViewTarget(Camera.Get());
	}

	FAutomationTestBase* Test;
	FString Map;
	FString OutDir;
	TArray<IstanbulScreenshotTests::FView> Views;
	int32 Index = 0;
	double Start = 0.0;
	double ViewStart = 0.0;
	bool bRequested = false;
	static constexpr double SettleSeconds = 4.0; // let Lumen / streaming / auto exposure settle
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
