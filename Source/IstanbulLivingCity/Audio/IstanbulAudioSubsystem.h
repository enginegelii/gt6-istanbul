// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "IstanbulAudioSubsystem.generated.h"

class UAudioComponent;
class USoundBase;
class USoundAttenuation;

/**
 * Background music and ambience layers. All sounds are the project's own synthesised audio (Tools/Audio/make_audio.py), imported to
 * /Game/Audio/Generated. Missing assets are tolerated: the game is simply silent.
 * Music: one looping track, toggled with N. Ambience: sea (near the water) and city (inland) loops cross-faded by listener height.
 */
UCLASS()
class ISTANBULLIVINGCITY_API UIstanbulAudioSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UIstanbulAudioSubsystem, STATGROUP_Tickables); }

	/** Loads /Game/Audio/Generated/<Name>. Returns nullptr when the audio has not been generated/imported. */
	static USoundBase* LoadSound(const TCHAR* Name);
	static USoundAttenuation* GetStreetAttenuation();

	/** One-shot world sound with the street attenuation. */
	static void PlayAt(const UObject* WorldContext, const TCHAR* Name, const FVector& Location, float Volume = 1.f, float Pitch = 1.f);

	UFUNCTION(BlueprintCallable, Category = "Istanbul|Audio")
	void ToggleMusic();

	UFUNCTION(BlueprintCallable, Category = "Istanbul|Audio")
	void SetMusicEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Istanbul|Audio")
	bool IsMusicOn() const { return bMusicOn; }

	bool HasMusic() const { return Music != nullptr; }

	/** Short text for the HUD ("now playing"), empty when nothing should be shown. */
	FText GetHudText() const;

	UPROPERTY(EditAnywhere, Category = "Istanbul|Audio")
	float MusicVolume = 0.34f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Music;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Sea;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> City;

	bool bStarted = false;
	bool bMusicOn = false;
	double HudUntil = 0.0;
};
