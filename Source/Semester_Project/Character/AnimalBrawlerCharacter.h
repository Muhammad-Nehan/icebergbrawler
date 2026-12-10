#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Networking/CustomNetSubsystem.h"
#include "Core/IceBrawlerGameConfig.h"
#include "AnimalBrawlerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UTextRenderComponent;
class UAnimSequence;
class AIcebergArenaActor;
class USceneComponent;
class UStaticMeshComponent;

UCLASS()
class SEMESTER_PROJECT_API AAnimalBrawlerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AAnimalBrawlerCharacter();

	void ConfigurePlayer(int32 InPlayerId, bool bInIsLocalPlayer, EAnimalChoice InAnimal, const FString& InPlayerName, UIceBrawlerGameConfig* InConfig);
	void SetLobbyShowcaseMode(bool bPlayFlourish = true);
	void ApplyServerSnapshot(const IceBrawlerNet::FPlayerSnapshot& Snap, float DeltaTime);
	void TriggerImpactFeedback(float Intensity);
	void SkipLocalEliminationAnimation();
	void SetPendingGameInputMode(bool bPending) { bPendingGameInputMode = bPending; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Character")
	int32 GetNetworkPlayerId() const { return NetworkPlayerId; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Character")
	EAnimalChoice GetAnimalChoice() const { return AnimalChoice; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Character")
	int32 GetCurrentHealth() const { return CurrentHealth; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Character")
	int32 GetCurrentStamina() const { return CurrentStamina; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Character")
	bool IsExhausted() const { return bIsExhausted; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Character")
	bool IsEliminated() const { return bEliminated; }

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Character")
	uint8 GetCurrentActionState() const { return CurrentActionState; }

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
	void MoveForward(float Value);
	void MoveRight(float Value);
	void TurnYaw(float Value);
	void LookPitch(float Value);

	void OnSprintPressed();
	void OnSprintReleased();
	void OnJumpPressed();
	void OnJumpReleased();
	void OnPunchPressed();
	void OnKickPressed();
	void OnDefendPressed();
	void OnDefendReleased();
	void OnDodgePressed();

	void LoadAnimalMeshAndAnimations();
	void PlayStateAnimation(uint8 NewState);
	AIcebergArenaActor* GetArenaActor();

	UPROPERTY(VisibleAnywhere, Category = "Visuals")
	TObjectPtr<USceneComponent> VisualPivot;

	UPROPERTY(VisibleAnywhere, Category = "Visuals")
	TObjectPtr<UStaticMeshComponent> GuardAuraMesh;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, Category = "Visuals")
	TObjectPtr<UTextRenderComponent> NameplateText;

	UPROPERTY()
	TObjectPtr<UIceBrawlerGameConfig> GameConfig;

	UPROPERTY()
	TMap<uint8, TObjectPtr<UAnimSequence>> StateAnimations;

	int32 NetworkPlayerId = 0;
	bool bIsLocalPlayer = false;
	EAnimalChoice AnimalChoice = EAnimalChoice::None;
	FString PlayerDisplayName;
	int32 CurrentHealth = 100;
	int32 CurrentStamina = 100;
	bool bIsExhausted = false;
	bool bEliminated = false;
	bool bSkippedElimAnim = false;
	uint8 CurrentActionState = 0;
	uint8 LastPlayedAnimState = 255;

	// Local input state sent via UDP
	float InputForward = 0.0f;
	float InputRight = 0.0f;
	bool bSprintHeld = false;
	bool bJumpHeld = false;
	bool bDefendHeld = false;
	bool bPunchQueued = false;
	bool bKickQueued = false;
	bool bDodgeQueued = false;

	UPROPERTY()
	TWeakObjectPtr<AIcebergArenaActor> CachedArena;

	UPROPERTY()
	TWeakObjectPtr<class UCustomNetSubsystem> CachedNet;

	UPROPERTY()
	TWeakObjectPtr<APlayerController> CachedLocalPC;

	FVector TargetServerPos = FVector::ZeroVector;
	FVector CurrentServerVel = FVector::ZeroVector;
	FVector PrevServerPos = FVector::ZeroVector;
	FVector PrevServerVel = FVector::ZeroVector;
	FRotator TargetServerRot = FRotator::ZeroRotator;
	bool bHasReceivedSnapshot = false;
	bool bHasTriggeredSeaSplash = false;
	bool bPendingGameInputMode = false;
	float InputSendAccum = 0.0f;

	// Procedural animation & camera feel state
	FRotator CurrentPivotTilt = FRotator::ZeroRotator;
	float SquashOffsetZ = 0.0f;
	float SquashVelZ = 0.0f;
	float SnowDustAccum = 0.0f;
	bool bLeftFootStepNext = true;
	float GuardPulseTime = 0.0f;
	float CameraShakeAmp = 0.0f;
	float PrevVisualYaw = 0.0f;
};
