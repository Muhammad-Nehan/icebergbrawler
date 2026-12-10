#pragma once

#include "CoreMinimal.h"
#include "Engine/StreamableManager.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "IceBrawlerSettingsSubsystem.generated.h"

class UAudioComponent;
class USoundBase;

/**
 * Persistent user settings, background music controller, and boot asset preloader.
 *
 * Extensibility guide:
 * Add future persistent settings (MasterVolume, SfxVolume, GraphicsQuality,
 * MouseSensitivity) here alongside bMusicEnabled using the same
 * GConfig section ("IceBrawler.UserSettings") in GGameUserSettingsIni,
 * then expose a row in SIceSettingsScreen via FIceSettingsRowDef.
 */
UCLASS()
class SEMESTER_PROJECT_API UIceBrawlerSettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Settings")
	bool IsMusicEnabled() const { return bMusicEnabled; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Settings")
	void SetMusicEnabled(bool bInEnabled);

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Audio")
	bool IsMusicPlaying() const;

	void TickMusic(UWorld* World, bool bInMatchGameplay, bool bWindowActive);

	bool IsBootSequenceDone() const { return bBootSequenceDone; }
	void MarkBootSequenceDone() { bBootSequenceDone = true; }

	float StartPreload();
	float GetPreloadProgress() const;

private:
	static constexpr const TCHAR* SettingsSection = TEXT("IceBrawler.UserSettings");
	static constexpr const TCHAR* MusicCueAssetPath = TEXT("/Game/StarterContent/Audio/Starter_Music_Cue.Starter_Music_Cue");

	bool bMusicEnabled = true;
	bool bBootSequenceDone = false;
	bool bAttemptedMusicLoad = false;
	float LastMusicTargetVolume = -1.0f;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> MusicSound = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicComponent = nullptr;

	FStreamableManager StreamableManager;
	TSharedPtr<FStreamableHandle> PreloadHandle;
};
