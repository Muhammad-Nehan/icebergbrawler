#include "Settings/IceBrawlerSettingsSubsystem.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundBase.h"
#include "UObject/SoftObjectPath.h"

void UIceBrawlerSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	bool bLoadedMusic = true;
	if (GConfig != nullptr)
	{
		GConfig->GetBool(SettingsSection, TEXT("bMusicEnabled"), bLoadedMusic, GGameUserSettingsIni);
	}
	bMusicEnabled = bLoadedMusic;
	bBootSequenceDone = false;
	bAttemptedMusicLoad = false;
	LastMusicTargetVolume = -1.0f;
}

void UIceBrawlerSettingsSubsystem::Deinitialize()
{
	if (PreloadHandle.IsValid())
	{
		PreloadHandle->CancelHandle();
		PreloadHandle.Reset();
	}

	if (MusicComponent != nullptr && IsValid(MusicComponent))
	{
		MusicComponent->Stop();
		MusicComponent = nullptr;
	}
	MusicSound = nullptr;

	Super::Deinitialize();
}

void UIceBrawlerSettingsSubsystem::SetMusicEnabled(bool bInEnabled)
{
	if (bMusicEnabled == bInEnabled)
	{
		return;
	}
	bMusicEnabled = bInEnabled;

	if (GConfig != nullptr)
	{
		GConfig->SetBool(SettingsSection, TEXT("bMusicEnabled"), bMusicEnabled, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}

	if (!bMusicEnabled && MusicComponent != nullptr && IsValid(MusicComponent) && MusicComponent->IsPlaying())
	{
		MusicComponent->FadeOut(0.5f, 0.0f);
		LastMusicTargetVolume = -1.0f;
	}
}

bool UIceBrawlerSettingsSubsystem::IsMusicPlaying() const
{
	return MusicComponent != nullptr && IsValid(MusicComponent) && MusicComponent->IsPlaying();
}

void UIceBrawlerSettingsSubsystem::TickMusic(UWorld* World, bool bInMatchGameplay, bool bWindowActive)
{
	if (World == nullptr)
	{
		return;
	}

	if (!bMusicEnabled)
	{
		if (MusicComponent != nullptr && IsValid(MusicComponent) && MusicComponent->IsPlaying() && LastMusicTargetVolume >= 0.0f)
		{
			MusicComponent->FadeOut(0.5f, 0.0f);
			LastMusicTargetVolume = -1.0f;
		}
		return;
	}

	const float TargetVolume = !bWindowActive ? 0.0f : (bInMatchGameplay ? 0.28f : 0.55f);

	if (MusicSound == nullptr && !bAttemptedMusicLoad)
	{
		bAttemptedMusicLoad = true;
		MusicSound = LoadObject<USoundBase>(nullptr, MusicCueAssetPath);
	}

	if (MusicSound == nullptr)
	{
		return;
	}

	if (MusicComponent == nullptr || !IsValid(MusicComponent))
	{
		MusicComponent = UGameplayStatics::CreateSound2D(
			World,
			MusicSound,
			1.0f,
			1.0f,
			0.0f,
			nullptr,
			true,
			false);
		if (MusicComponent != nullptr)
		{
			MusicComponent->bIsUISound = true;
			MusicComponent->FadeIn(1.5f, TargetVolume);
			LastMusicTargetVolume = TargetVolume;
		}
		return;
	}

	if (!MusicComponent->IsPlaying())
	{
		MusicComponent->FadeIn(1.5f, TargetVolume);
		LastMusicTargetVolume = TargetVolume;
		return;
	}

	if (!FMath::IsNearlyEqual(TargetVolume, LastMusicTargetVolume, 0.01f))
	{
		MusicComponent->AdjustVolume(0.4f, TargetVolume);
		LastMusicTargetVolume = TargetVolume;
	}
}

float UIceBrawlerSettingsSubsystem::StartPreload()
{
	if (PreloadHandle.IsValid())
	{
		return GetPreloadProgress();
	}

	static const TCHAR* AnimalKeys[] = {
		TEXT("PolarBear"),
		TEXT("GrizzlyBear"),
		TEXT("ArcticWolf"),
		TEXT("ArcticFox"),
		TEXT("SnowLeopard")
	};

	static const TCHAR* AnimNames[] = {
		TEXT("Idle"),
		TEXT("Walk"),
		TEXT("Run"),
		TEXT("Sprint"),
		TEXT("Jump"),
		TEXT("Punch"),
		TEXT("Kick"),
		TEXT("Defend"),
		TEXT("Dodge"),
		TEXT("Fall"),
		TEXT("Knockdown"),
		TEXT("Recovery"),
		TEXT("Elimination")
	};

	TArray<FSoftObjectPath> AssetsToLoad;
	AssetsToLoad.Add(FSoftObjectPath(MusicCueAssetPath));
	for (const TCHAR* Key : AnimalKeys)
	{
		AssetsToLoad.Add(FSoftObjectPath(FString::Printf(TEXT("/Game/Animals/%s/SKM_%s.SKM_%s"), Key, Key, Key)));
		for (const TCHAR* Anim : AnimNames)
		{
			AssetsToLoad.Add(FSoftObjectPath(FString::Printf(
				TEXT("/Game/Animals/%s/Animations/A_%s_%s.A_%s_%s"),
				Key, Key, Anim, Key, Anim)));
		}
	}

	PreloadHandle = StreamableManager.RequestAsyncLoad(AssetsToLoad, FStreamableDelegate(), FStreamableManager::DefaultAsyncLoadPriority, false, false, TEXT("IceBrawlerBootPreload"));
	return GetPreloadProgress();
}

float UIceBrawlerSettingsSubsystem::GetPreloadProgress() const
{
	if (!PreloadHandle.IsValid() || PreloadHandle->HasLoadCompletedOrStalled() || PreloadHandle->WasCanceled())
	{
		return 1.0f;
	}
	return FMath::Clamp(PreloadHandle->GetProgress(), 0.0f, 1.0f);
}
