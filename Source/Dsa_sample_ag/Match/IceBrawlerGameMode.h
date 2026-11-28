#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DSA/CustomHashMap.h"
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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "IceBrawler|Config")
	TObjectPtr<UIceBrawlerGameConfig> GameConfig;

protected:
	UFUNCTION()
	void HandleRoundStarted(int32 RoundNumber);

	UFUNCTION()
	void HandleCombatEvent(int32 AttackerId, int32 VictimId, uint8 EventKind, int32 Damage);

	UFUNCTION()
	void HandlePlayerEliminated(int32 PlayerId);

private:
	void SpawnOrResetPlayers();

	UPROPERTY()
	TObjectPtr<AIcebergArenaActor> ArenaActor;

	IceBrawlerDSA::TCustomHashMap<uint32, AAnimalBrawlerCharacter*> SpawnedCharacters;
};
