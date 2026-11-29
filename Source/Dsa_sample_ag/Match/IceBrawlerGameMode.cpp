#include "IceBrawlerGameMode.h"
#include "Arena/IcebergArenaActor.h"
#include "Character/AnimalBrawlerCharacter.h"
#include "Core/IceBrawlerGameConfig.h"
#include "UI/IceBrawlerHUD.h"
#include "Camera/CameraActor.h"
#include "Kismet/GameplayStatics.h"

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
		const FVector MenuCamLoc(-2550.0f, -1550.0f, 780.0f);
		const FRotator MenuCamRot = (FVector(200.0f, 120.0f, 110.0f) - MenuCamLoc).Rotation();
		if (AllCams.Num() > 0 && AllCams[0] != nullptr)
		{
			AllCams[0]->SetActorLocationAndRotation(MenuCamLoc, MenuCamRot);
			PC->SetViewTarget(AllCams[0]);
		}
		else if (ACameraActor* MenuCam = GetWorld()->SpawnActor<ACameraActor>(MenuCamLoc, MenuCamRot))
		{
			PC->SetViewTarget(MenuCam);
		}
	}

	if (UCustomNetSubsystem* Net = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCustomNetSubsystem>() : nullptr)
	{
		Net->OnRoundStarted.AddDynamic(this, &AIceBrawlerGameMode::HandleRoundStarted);
		Net->OnCombatEventReceived.AddDynamic(this, &AIceBrawlerGameMode::HandleCombatEvent);
		Net->OnPlayerEliminatedNet.AddDynamic(this, &AIceBrawlerGameMode::HandlePlayerEliminated);
	}
}

void AIceBrawlerGameMode::HandleRoundStarted(int32 /*RoundNumber*/)
{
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
				PC->SetInputMode(FInputModeGameOnly());
				PC->bShowMouseCursor = false;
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

	if (EventKind == 7) // Safety rope broken by high-speed runner/dodger
	{
		if (ArenaActor != nullptr)
		{
			ArenaActor->BreakRopeSpan(VictimId);
		}
		if (Attacker != nullptr)
		{
			Attacker->TriggerImpactFeedback(0.55f);
		}
		return;
	}

	if (EventKind == 8) // Solid glacier / torch bounce impact
	{
		if (Attacker != nullptr)
		{
			if (ArenaActor != nullptr)
			{
				ArenaActor->SpawnImpactBurst(Attacker->GetActorLocation(), true);
			}
			Attacker->TriggerImpactFeedback(0.95f);
		}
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
}
