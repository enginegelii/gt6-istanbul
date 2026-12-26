// ISTANBUL - A LIVING CITY. Original project code.

#include "Audio/IstanbulAudioSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "IstanbulLivingCity.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "IstanbulAudio"

bool UIstanbulAudioSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

USoundBase* UIstanbulAudioSubsystem::LoadSound(const TCHAR* Name)
{
	const FString Path = FString::Printf(TEXT("/Game/Audio/Generated/%s.%s"), Name, Name);
	return Cast<USoundBase>(FSoftObjectPath(Path).TryLoad());
}

USoundAttenuation* UIstanbulAudioSubsystem::GetStreetAttenuation()
{
	return Cast<USoundAttenuation>(FSoftObjectPath(TEXT("/Game/Audio/Generated/ATT_Street.ATT_Street")).TryLoad());
}

void UIstanbulAudioSubsystem::PlayAt(const UObject* WorldContext, const TCHAR* Name, const FVector& Location, float Volume, float Pitch)
{
	if (USoundBase* Sound = LoadSound(Name))
	{
		UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, Location, Volume, Pitch, 0.f, GetStreetAttenuation());
	}
}

void UIstanbulAudioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.GetMapName().Contains(TEXT("L_Istanbul")))
	{
		return;
	}
	auto Make = [&InWorld](const TCHAR* Name, float Volume) -> UAudioComponent*
	{
		USoundBase* Sound = LoadSound(Name);
		if (!Sound)
		{
			UE_LOG(LogIstanbul, Warning, TEXT("Audio: %s is missing (run Tools/Audio/make_audio.py and Tools/UnrealPython/import_audio.py)"), Name);
			return nullptr;
		}
		UAudioComponent* Comp = UGameplayStatics::CreateSound2D(&InWorld, Sound, Volume, 1.f, 0.f, nullptr, false, false);
		if (Comp)
		{
			Comp->bIsUISound = false;
			Comp->bAutoDestroy = false;
		}
		return Comp;
	};
	Music = Make(TEXT("MUS_BogazNeon"), MusicVolume);
	Sea = Make(TEXT("AMB_Sea"), 0.3f);
	City = Make(TEXT("AMB_City"), 0.2f);
	if (Sea) { Sea->Play(); }
	if (City) { City->Play(); }
	bStarted = true;
	SetMusicEnabled(true);
	UE_LOG(LogIstanbul, Log, TEXT("Audio: music %s, sea %s, city %s"), Music ? TEXT("ok") : TEXT("none"), Sea ? TEXT("ok") : TEXT("none"), City ? TEXT("ok") : TEXT("none"));
}

void UIstanbulAudioSubsystem::SetMusicEnabled(bool bEnabled)
{
	bMusicOn = bEnabled && Music != nullptr;
	if (Music)
	{
		if (bMusicOn)
		{
			if (Music->bIsPaused)
			{
				Music->SetPaused(false);
			}
			else if (!Music->IsPlaying())
			{
				Music->FadeIn(2.5f, MusicVolume);
			}
		}
		else
		{
			Music->SetPaused(true);
		}
	}
	HudUntil = FPlatformTime::Seconds() + (bMusicOn ? 9.0 : 3.0);
}

void UIstanbulAudioSubsystem::ToggleMusic()
{
	SetMusicEnabled(!bMusicOn);
	UE_LOG(LogIstanbul, Log, TEXT("Audio: music %s"), bMusicOn ? TEXT("on") : TEXT("off"));
}

FText UIstanbulAudioSubsystem::GetHudText() const
{
	if (!Music || FPlatformTime::Seconds() > HudUntil)
	{
		return FText::GetEmpty();
	}
	return bMusicOn ? LOCTEXT("NowPlaying", "Çalıyor: Boğaz Neon   (N: müziği kapat)") : LOCTEXT("MusicOff", "Müzik kapalı   (N: aç)");
}

void UIstanbulAudioSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bStarted || (!Sea && !City))
	{
		return;
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	// The sea is at Z 0 and the city climbs away from it: listener height is a good enough proxy for "how close is the water".
	const float Z = PC->PlayerCameraManager->GetCameraLocation().Z;
	const float Near = FMath::Pow(FMath::Clamp(1.f - (Z - 250.f) / 2600.f, 0.f, 1.f), 1.5f);
	if (Sea)
	{
		Sea->SetVolumeMultiplier(0.03f + 0.42f * Near);
	}
	if (City)
	{
		City->SetVolumeMultiplier(0.14f + 0.2f * (1.f - Near));
	}
}

#undef LOCTEXT_NAMESPACE
