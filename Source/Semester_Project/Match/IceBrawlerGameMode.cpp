#include "IceBrawlerGameMode.h"
#include "Arena/IcebergArenaActor.h"
#include "Character/AnimalBrawlerCharacter.h"
#include "Core/IceBrawlerGameConfig.h"
#include "UI/IceBrawlerHUD.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Widgets/SWindow.h"

static bool IsGameModeViewportActive(UWorld* World)
{
	if (World == nullptr || !FSlateApplication::IsInitialized())
	{
		return true;
	}
	if (World->WorldType != EWorldType::PIE)
	{
		return FSlateApplication::Get().IsActive();
	}
	UGameViewportClient* GVC = World->GetGameViewport();
	TSharedPtr<SWindow> MyWin = GVC ? GVC->GetWindow() : nullptr;
	if (!MyWin.IsValid())
	{
		return true;
	}
	return MyWin == FSlateApplication::Get().GetActiveTopLevelWindow();
}

static void PruneDisconnectedCharacters(
	IceBrawlerDSA::HashMap<uint32, AAnimalBrawlerCharacter*>& SpawnedCharacters,
	const TArray<FClientPlayerView>& Players)
{
	TArray<uint32> StalePids;
	SpawnedCharacters.ForEach([&](const uint32& Pid, AAnimalBrawlerCharacter*& Char)
	{
		bool bStillPresent = false;
		for (const FClientPlayerView& View : Players)
		{
			if (static_cast<uint32>(View.PlayerId) == Pid)
			{
				bStillPresent = true;
				break;
			}
		}
		if (!bStillPresent)
		{
			if (Char != nullptr)
			{
				Char->Destroy();
				Char = nullptr;
			}
			StalePids.Add(Pid);
		}
	});
	for (uint32 Pid : StalePids)
	{
		SpawnedCharacters.Remove(Pid);
	}
}

AIceBrawlerGameMode::AIceBrawlerGameMode()
{
	DefaultPawnClass = nullptr; // Spawned dynamically per networked player
	HUDClass = AIceBrawlerHUD::StaticClass();
}

void AIceBrawlerGameMode::BeginPlay()
{
	Super::BeginPlay();

	TArray<AActor*> FoundArenas;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AIcebergArenaActor::StaticClass(), FoundArenas);
	if (FoundArenas.Num() > 0)
	{
		ArenaActor = Cast<AIcebergArenaActor>(FoundArenas[0]);
	}
	else
	{
		ArenaActor = GetWorld()->SpawnActor<AIcebergArenaActor>(AIcebergArenaActor::StaticClass(), FTransform::Identity);
	}

	// Frame menu background camera smoothly over the snowy iceberg arena, clear polar ocean & glaciers
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		TArray<AActor*> AllCams;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), ACameraActor::StaticClass(), AllCams);
		if (AllCams.Num() > 0 && AllCams[0] != nullptr)
		{
			MenuCameraActor = AllCams[0];
		}
		else
		{
			MenuCameraActor = GetWorld()->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		}
		ApplyMenuOrShowcaseCamera(false);
	}

	if (UCustomNetSubsystem* Net = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCustomNetSubsystem>() : nullptr)
	{
		Net->OnConnectionStatusChanged.AddDynamic(this, &AIceBrawlerGameMode::HandleConnectionStatusChanged);
		Net->OnLobbyUpdated.AddDynamic(this, &AIceBrawlerGameMode::HandleLobbyUpdated);
		Net->OnRoundStarted.AddDynamic(this, &AIceBrawlerGameMode::HandleRoundStarted);
		Net->OnCombatEventReceived.AddDynamic(this, &AIceBrawlerGameMode::HandleCombatEvent);
		Net->OnPlayerEliminatedNet.AddDynamic(this, &AIceBrawlerGameMode::HandlePlayerEliminated);
	}
}

void AIceBrawlerGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(SpectatorSwitchTimer);
	}
	if (UCustomNetSubsystem* Net = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCustomNetSubsystem>() : nullptr)
	{
		Net->OnConnectionStatusChanged.RemoveDynamic(this, &AIceBrawlerGameMode::HandleConnectionStatusChanged);
		Net->OnLobbyUpdated.RemoveDynamic(this, &AIceBrawlerGameMode::HandleLobbyUpdated);
		Net->OnRoundStarted.RemoveDynamic(this, &AIceBrawlerGameMode::HandleRoundStarted);
		Net->OnCombatEventReceived.RemoveDynamic(this, &AIceBrawlerGameMode::HandleCombatEvent);
		Net->OnPlayerEliminatedNet.RemoveDynamic(this, &AIceBrawlerGameMode::HandlePlayerEliminated);
	}
	DestroyLobbyPreview();
	Super::EndPlay(EndPlayReason);
}

void AIceBrawlerGameMode::ApplyMenuOrShowcaseCamera(bool bLobbyShowcase)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (MenuCameraActor == nullptr)
	{
		return;
	}

	if (bLobbyShowcase)
	{
		// Showcase angle framing the 3D brawler cleanly in the left-center stage clear of right dossier & bottom cards
		const FVector CamLoc(-460.0f, -195.0f, 198.0f);
		const FRotator CamRot = (FVector(-85.0f, 110.0f, 108.0f) - CamLoc).Rotation();
		MenuCameraActor->SetActorLocationAndRotation(CamLoc, CamRot);
	}
	else
	{
		const FVector MenuCamLoc(-2550.0f, -1550.0f, 780.0f);
		const FRotator MenuCamRot = (FVector(200.0f, 120.0f, 110.0f) - MenuCamLoc).Rotation();
		MenuCameraActor->SetActorLocationAndRotation(MenuCamLoc, MenuCamRot);
	}

	if (PC != nullptr)
	{
		if (PC->GetViewTarget() != MenuCameraActor)
		{
			PC->SetViewTarget(MenuCameraActor);
		}
		if (!PC->bShowMouseCursor)
		{
			PC->bShowMouseCursor = true;
			if (IsGameModeViewportActive(GetWorld()))
			{
				PC->SetInputMode(FInputModeGameAndUI());
			}
		}
	}
}

void AIceBrawlerGameMode::DestroyLobbyPreview()
{
	if (LobbyPreviewActor != nullptr)
	{
		LobbyPreviewActor->Destroy();
		LobbyPreviewActor = nullptr;
	}
	ActivePreviewChoice = EAnimalChoice::None;
	LobbyPreviewYawDeg = -146.0f;
}

void AIceBrawlerGameMode::AddLobbyPreviewYaw(float DeltaYawDeg)
{
	LobbyPreviewYawDeg = FRotator::NormalizeAxis(LobbyPreviewYawDeg + DeltaYawDeg);
	if (LobbyPreviewActor != nullptr)
	{
		LobbyPreviewActor->SetActorRotation(FRotator(0.0f, LobbyPreviewYawDeg, 0.0f));
	}
}

void AIceBrawlerGameMode::PreviewLobbyAnimal(EAnimalChoice Choice)
{
	if (Choice == EAnimalChoice::None || GetWorld() == nullptr)
	{
		return;
	}

	ApplyMenuOrShowcaseCamera(true);

	const FVector ShowcaseLoc(-60.0f, 30.0f, 92.0f);
	const FRotator ShowcaseRot(0.0f, LobbyPreviewYawDeg, 0.0f);
	const bool bAnimalChanged = (ActivePreviewChoice != Choice) || (LobbyPreviewActor == nullptr);

	if (LobbyPreviewActor == nullptr)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		LobbyPreviewActor = GetWorld()->SpawnActor<AAnimalBrawlerCharacter>(
			AAnimalBrawlerCharacter::StaticClass(),
			FTransform(ShowcaseRot, ShowcaseLoc),
			Params);
	}
	else
	{
		LobbyPreviewActor->SetActorLocationAndRotation(ShowcaseLoc, ShowcaseRot);
	}

	if (LobbyPreviewActor != nullptr && bAnimalChanged)
	{
		ActivePreviewChoice = Choice;
		LobbyPreviewActor->ConfigurePlayer(0, false, Choice, TEXT(""), GameConfig);
		LobbyPreviewActor->SetLobbyShowcaseMode(true);
		LobbyPreviewActor->SetActorRotation(ShowcaseRot);
	}
}

void AIceBrawlerGameMode::HandleConnectionStatusChanged(bool bConnected, int32 /*AssignedPlayerId*/)
{
	if (!bConnected)
	{
		if (GetWorld() != nullptr)
		{
			GetWorld()->GetTimerManager().ClearTimer(SpectatorSwitchTimer);
		}
		DestroyLobbyPreview();
		SpawnedCharacters.ForEach([](const uint32& /*Key*/, AAnimalBrawlerCharacter*& Char)
		{
			if (Char != nullptr)
			{
				Char->Destroy();
				Char = nullptr;
			}
		});
		SpawnedCharacters.Clear();
		ApplyMenuOrShowcaseCamera(false);
	}
}

void AIceBrawlerGameMode::HandleLobbyUpdated(EGameMatchPhase Phase, float /*CountdownSec*/, const TArray<FClientPlayerView>& Players)
{
	if (Phase != EGameMatchPhase::Playing && GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(SpectatorSwitchTimer);
	}
	if (Phase == EGameMatchPhase::Lobby)
	{
		UCustomNetSubsystem* Net = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCustomNetSubsystem>() : nullptr;
		const int32 LocalId = Net ? Net->GetLocalPlayerId() : 0;
		EAnimalChoice Desired = ActivePreviewChoice;
		for (const FClientPlayerView& P : Players)
		{
			if (P.PlayerId == LocalId && P.Animal != EAnimalChoice::None)
			{
				Desired = P.Animal;
				break;
			}
		}
		if (Desired == EAnimalChoice::None)
		{
			Desired = EAnimalChoice::PolarBear;
		}
		if (LobbyPreviewActor == nullptr || ActivePreviewChoice != Desired)
		{
			PreviewLobbyAnimal(Desired);
		}
	}
	else if (Phase == EGameMatchPhase::Matchmaking)
	{
		DestroyLobbyPreview();
		ApplyMenuOrShowcaseCamera(false);
	}
	else if (Phase == EGameMatchPhase::Playing || Phase == EGameMatchPhase::RoundResults)
	{
		DestroyLobbyPreview();
		PruneDisconnectedCharacters(SpawnedCharacters, Players);
	}
	else
	{
		DestroyLobbyPreview();
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			PC->bShowMouseCursor = true;
			if (IsGameModeViewportActive(GetWorld()))
			{
				PC->SetInputMode(FInputModeGameAndUI());
			}
		}
	}
}

void AIceBrawlerGameMode::HandleRoundStarted(int32 /*RoundNumber*/)
{
	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(SpectatorSwitchTimer);
	}
	DestroyLobbyPreview();
	if (ArenaActor != nullptr)
	{
		ArenaActor->ResetArenaObstacles();
	}
	SpawnOrResetPlayers();

	if (GameConfig != nullptr && GameConfig->RoundStartSound != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, GameConfig->RoundStartSound);
	}
}

void AIceBrawlerGameMode::SpawnOrResetPlayers()
{
	UCustomNetSubsystem* Net = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCustomNetSubsystem>() : nullptr;
	if (Net == nullptr || ArenaActor == nullptr)
	{
		return;
	}

	const TArray<FClientPlayerView>& Players = Net->GetCachedPlayers();
	PruneDisconnectedCharacters(SpawnedCharacters, Players);
	const int32 LocalId = Net->GetLocalPlayerId();
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);

	for (int32 i = 0; i < Players.Num(); ++i)
	{
		const FClientPlayerView& View = Players[i];
		const uint32 Pid = static_cast<uint32>(View.PlayerId);
		const FTransform SpawnTf = ArenaActor->GetSpawnTransform(i);

		AAnimalBrawlerCharacter** ExistingPtr = SpawnedCharacters.Find(Pid);
		AAnimalBrawlerCharacter* Char = (ExistingPtr != nullptr) ? *ExistingPtr : nullptr;
		if (Char == nullptr)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Char = GetWorld()->SpawnActor<AAnimalBrawlerCharacter>(AAnimalBrawlerCharacter::StaticClass(), SpawnTf, Params);
			if (Char != nullptr)
			{
				SpawnedCharacters.Insert(Pid, Char);
			}
		}
		else
		{
			Char->SetActorTransform(SpawnTf);
		}

		if (Char != nullptr)
		{
			const bool bIsLocal = (View.PlayerId == LocalId);
			Char->ConfigurePlayer(View.PlayerId, bIsLocal, View.Animal, View.PlayerName, GameConfig);
			if (bIsLocal && PC != nullptr)
			{
				PC->Possess(Char);
				PC->SetViewTarget(Char);
				PC->SetControlRotation(FRotator(-22.0f, SpawnTf.GetRotation().Rotator().Yaw, 0.0f));
				if (PC->PlayerCameraManager != nullptr)
				{
					PC->PlayerCameraManager->ViewPitchMin = -72.0f;
					PC->PlayerCameraManager->ViewPitchMax = 12.0f;
				}
				PC->bShowMouseCursor = false;
				if (IsGameModeViewportActive(GetWorld()))
				{
					PC->SetInputMode(FInputModeGameOnly());
					Char->SetPendingGameInputMode(false);
				}
				else
				{
					Char->SetPendingGameInputMode(true);
				}
			}
		}
	}
}

void AIceBrawlerGameMode::HandleCombatEvent(int32 AttackerId, int32 VictimId, uint8 EventKind, int32 /*Damage*/)
{
	AAnimalBrawlerCharacter** AttackerPtr = SpawnedCharacters.Find(static_cast<uint32>(AttackerId));
	AAnimalBrawlerCharacter** VictimPtr = SpawnedCharacters.Find(static_cast<uint32>(VictimId));
	AAnimalBrawlerCharacter* Attacker = (AttackerPtr != nullptr) ? *AttackerPtr : nullptr;
	AAnimalBrawlerCharacter* Victim = (VictimPtr != nullptr) ? *VictimPtr : nullptr;

	if (EventKind == 7 || EventKind == 8)
	{
		return;
	}

	// Visual frost shockwave & camera/squash impact feedback
	if (Victim != nullptr)
	{
		const FVector HitLoc = (Attacker != nullptr)
			? ((Attacker->GetActorLocation() + Victim->GetActorLocation()) * 0.5f)
			: Victim->GetActorLocation();
		const bool bHeavyOrBlock = (EventKind == 2 || EventKind == 3 || EventKind == 6);
		if (ArenaActor != nullptr)
		{
			ArenaActor->SpawnImpactBurst(HitLoc, bHeavyOrBlock);
		}
		Victim->TriggerImpactFeedback(bHeavyOrBlock ? 1.25f : 0.80f);
		if (Attacker != nullptr)
		{
			Attacker->TriggerImpactFeedback(bHeavyOrBlock ? 0.70f : 0.45f);
		}
	}

	if (GameConfig == nullptr)
	{
		return;
	}

	USoundBase* Sfx = nullptr;
	if (EventKind == 1) Sfx = GameConfig->PunchImpactSound;
	else if (EventKind == 2) Sfx = GameConfig->KickImpactSound;
	else if (EventKind == 3) Sfx = GameConfig->SprintCollisionSound;

	if (Sfx != nullptr && Victim != nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sfx, Victim->GetActorLocation());
	}
}

void AIceBrawlerGameMode::SwitchToEliminatedSpectatorCamera()
{
	UCustomNetSubsystem* Net = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCustomNetSubsystem>() : nullptr;
	if (Net == nullptr || Net->GetCurrentPhase() != EGameMatchPhase::Playing || Net->GetActivePlayerCount() < 1)
	{
		return;
	}
	if (MenuCameraActor != nullptr)
	{
		const FVector SpecLoc(-2150.0f, -1250.0f, 1150.0f);
		const FRotator SpecRot = (FVector(0.0f, 0.0f, 80.0f) - SpecLoc).Rotation();
		MenuCameraActor->SetActorLocationAndRotation(SpecLoc, SpecRot);
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			PC->SetViewTargetWithBlend(MenuCameraActor, 0.55f);
		}
	}
}

void AIceBrawlerGameMode::HandlePlayerEliminated(int32 PlayerId)
{
	if (GameConfig != nullptr && GameConfig->EliminationSound != nullptr)
	{
		AAnimalBrawlerCharacter** CharPtr = SpawnedCharacters.Find(static_cast<uint32>(PlayerId));
		if (CharPtr != nullptr && *CharPtr != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, GameConfig->EliminationSound, (*CharPtr)->GetActorLocation());
		}
	}

	UCustomNetSubsystem* Net = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCustomNetSubsystem>() : nullptr;
	if (Net != nullptr && PlayerId == Net->GetLocalPlayerId() && !Net->IsSoloPractice() && Net->GetActivePlayerCount() >= 1 && GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().SetTimer(
			SpectatorSwitchTimer,
			this,
			&AIceBrawlerGameMode::SwitchToEliminatedSpectatorCamera,
			1.10f,
			false);
	}
}
