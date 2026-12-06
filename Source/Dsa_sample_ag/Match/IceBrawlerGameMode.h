#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DSA/DataStructures/HashTable/CustomHashMap.h"
#include "Networking/CustomNetSubsystem.h"
#include "IceBrawlerGameMode.generated.h"

class AIcebergArenaActor;
class AAnimalBrawlerCharacter;
class UIceBrawlerGameConfig;

UCLASS()
class DSA_SAMPLE_AG_API AIceBrawlerGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AIceBrawlerGameMode();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void PreviewLobbyAnimal(EAnimalChoice Choice);
	void AddLobbyPreviewYaw(float DeltaYawDeg);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "IceBrawler|Config")
	TObjectPtr<UIceBrawlerGameConfig> GameConfig;

protected:
	UFUNCTION()
	void HandleConnectionStatusChanged(bool bConnected, int32 AssignedPlayerId);

	UFUNCTION()
	void HandleLobbyUpdated(EGameMatchPhase Phase, float CountdownSec, const TArray<FClientPlayerView>& Players);

	UFUNCTION()
	void HandleRoundStarted(int32 RoundNumber);

	UFUNCTION()
	void HandleCombatEvent(int32 AttackerId, int32 VictimId, uint8 EventKind, int32 Damage);

	UFUNCTION()
	void HandlePlayerEliminated(int32 PlayerId);

private:
	void SpawnOrResetPlayers();
	void DestroyLobbyPreview();
	void ApplyMenuOrShowcaseCamera(bool bLobbyShowcase);
	void SwitchToEliminatedSpectatorCamera();

	UPROPERTY()
	TObjectPtr<AIcebergArenaActor> ArenaActor;

	UPROPERTY()
	TObjectPtr<AActor> MenuCameraActor;

	UPROPERTY()
	TObjectPtr<AAnimalBrawlerCharacter> LobbyPreviewActor;

	EAnimalChoice ActivePreviewChoice = EAnimalChoice::None;
	float LobbyPreviewYawDeg = -146.0f;
	FTimerHandle SpectatorSwitchTimer;
	IceBrawlerDSA::TCustomHashMap<uint32, AAnimalBrawlerCharacter*> SpawnedCharacters;
};
