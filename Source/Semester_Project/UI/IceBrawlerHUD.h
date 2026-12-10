#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Networking/CustomNetSubsystem.h"
#include "IceBrawlerHUD.generated.h"

class SIceBrawlerRootWidget;

UCLASS()
class SEMESTER_PROJECT_API AIceBrawlerHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;

protected:
	UFUNCTION()
	void HandleRoundStarted(int32 RoundNumber);

	UFUNCTION()
	void HandleCombatEvent(int32 AttackerId, int32 VictimId, uint8 EventKind, int32 Damage);

	UFUNCTION()
	void HandlePlayerEliminated(int32 PlayerId);

	UFUNCTION()
	void HandleRoundOrMatchEnded(bool bIsFinalMatch, int32 WinnerPlayerId, const TArray<FClientPlayerView>& RankedEntries);

private:
	TSharedPtr<SIceBrawlerRootWidget> RootWidget;
};
