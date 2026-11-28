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

	// Point menu camera at the iceberg overview camera if present
	TArray<AActor*> FoundCameras;
	UGameplayStatics::GetAllActorsWithTag(GetWorld(), FName("MenuCamera"), FoundCameras);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		TArray<AActor*> AllCams;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), ACameraActor::StaticClass(), AllCams);
		if (AllCams.Num() > 0)
		{
			PC->SetViewTarget(AllCams[0]);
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
				PC->SetControlRotation(FRotator(-18.0f, SpawnTf.GetRotation().Rotator().Yaw, 0.0f));
				PC->SetInputMode(FInputModeGameOnly());
				PC->bShowMouseCursor = false;
			}
		}
	}
}

void AIceBrawlerGameMode::HandleCombatEvent(int32 /*AttackerId*/, int32 VictimId, uint8 EventKind, int32 /*Damage*/)
{
	if (GameConfig == nullptr)
	{
		return;
	}

	USoundBase* Sfx = nullptr;
	if (EventKind == 1) Sfx = GameConfig->PunchImpactSound;
	else if (EventKind == 2) Sfx = GameConfig->KickImpactSound;
	else if (EventKind == 3) Sfx = GameConfig->SprintCollisionSound;

	if (Sfx != nullptr)
	{
		AAnimalBrawlerCharacter** VictimPtr = SpawnedCharacters.Find(static_cast<uint32>(VictimId));
		if (VictimPtr != nullptr && *VictimPtr != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sfx, (*VictimPtr)->GetActorLocation());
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
}
