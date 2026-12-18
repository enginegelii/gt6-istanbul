// ISTANBUL - A LIVING CITY. Original project code.

#include "UI/IstanbulHUD.h"

#include "Camera/CameraModeComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Interaction/InteractionComponent.h"
#include "Player/IstanbulCharacter.h"
#include "Marine/IstanbulBoat.h"

#define LOCTEXT_NAMESPACE "IstanbulHUD"

void AIstanbulHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!bShowIstanbulHud || !Canvas)
	{
		return;
	}

	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	const AIstanbulCharacter* Character = Cast<AIstanbulCharacter>(GetOwningPawn());

	// Data attribution required by the OpenStreetMap (ODbL) and Copernicus DEM licences on geodata-built maps.
	if (GetWorld() && GetWorld()->GetMapName().Contains(TEXT("L_Galata")))
	{
		static const FString Attribution = TEXT("Harita verisi \u00A9 OpenStreetMap katk\u0131c\u0131lar\u0131 (ODbL)  \u00B7  Y\u00FCkseklik: Copernicus WorldDEM-30 \u00A9 DLR e.V., Airbus DS");
		DrawText(Attribution, FLinearColor(1.f, 1.f, 1.f, 0.55f), 24.f, Canvas->ClipY - 30.f, Font, 0.75f);
	}

	if (const AIstanbulBoat* Boat = Cast<AIstanbulBoat>(GetOwningPawn()))
	{
		if (bShowControlsHint)
		{
			const FText Hint = LOCTEXT("BoatHint",
				"W/S: Gaz kolu   A/D: Dümen   Boşluk: Boşa al   R: Motor   F: İn   E: İskeleye çık   V: Kamera   L: Seyir fenerleri   H: Korna");
			DrawText(Hint.ToString(), FLinearColor(1.f, 1.f, 1.f, 0.75f), 24.f, 20.f, Font, 0.9f);
		}
		const FString Status = FString::Printf(TEXT("%s   %s %d%%   %s %.1f kn"),
			*(Boat->IsEngineRunning() ? LOCTEXT("EngineOn", "Motor: Açık") : LOCTEXT("EngineOff", "Motor: Kapalı")).ToString(),
			*LOCTEXT("Throttle", "Gaz:").ToString(), FMath::RoundToInt(Boat->GetThrottleLever() * 100.f),
			*LOCTEXT("Speed", "Hız:").ToString(), Boat->GetSpeedKnots());
		float W = 0.f, H = 0.f;
		GetTextSize(Status, W, H, Font, 1.2f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), Canvas->ClipX - W - 48.f, Canvas->ClipY - H - 40.f, W + 28.f, H + 16.f);
		DrawText(Status, FLinearColor::White, Canvas->ClipX - W - 34.f, Canvas->ClipY - H - 32.f, Font, 1.2f);
		return;
	}

	if (bShowControlsHint)
	{
		const FText Hint = LOCTEXT("ControlsHint",
			"WASD: Yürü   Shift: Koş   Boşluk: Zıpla   Ctrl: Çömel   E: Etkileşim   V: Kamera   C: Arkana bak");
		DrawText(Hint.ToString(), FLinearColor(1.f, 1.f, 1.f, 0.75f), 24.f, 20.f, Font, 0.9f);

		if (Character && Character->IsSwimming())
		{
			const FText SwimHint = LOCTEXT("SwimHint", "Yüzüyorsun — Boşluk: Yukarı / kenara tırman   Ctrl: Dal   Shift: Hızlı yüz");
			DrawText(SwimHint.ToString(), FLinearColor(0.7f, 0.9f, 1.f, 0.9f), 24.f, 68.f, Font, 0.9f);
		}

		if (Character && Character->GetCameraMode())
		{
			const bool bFirst = Character->GetCameraMode()->GetMode() == EIstanbulCameraMode::FirstPerson;
			const FText ModeText = bFirst ? LOCTEXT("FirstPerson", "Kamera: Birinci şahıs") : LOCTEXT("ThirdPerson", "Kamera: Üçüncü şahıs");
			DrawText(ModeText.ToString(), FLinearColor(1.f, 1.f, 1.f, 0.6f), 24.f, 44.f, Font, 0.85f);
		}
	}

	if (Character && Character->GetInteraction())
	{
		const FText Prompt = Character->GetInteraction()->GetFocusPrompt();
		if (!Prompt.IsEmpty())
		{
			const FString Line = FString::Printf(TEXT("[E]  %s"), *Prompt.ToString());
			float W = 0.f, H = 0.f;
			GetTextSize(Line, W, H, Font, 1.2f);
			const float X = (Canvas->ClipX - W) * 0.5f;
			const float Y = Canvas->ClipY * 0.78f;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), X - 14.f, Y - 8.f, W + 28.f, H + 16.f);
			DrawText(Line, FLinearColor::White, X, Y, Font, 1.2f);
		}
	}
}

#undef LOCTEXT_NAMESPACE
