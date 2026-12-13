#include "AnimalBrawlerCharacter.h"
#include "Arena/IcebergArenaActor.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/SWindow.h"

static bool IsLocalPieViewportActive(UWorld* World)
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

AAnimalBrawlerCharacter::AAnimalBrawlerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false; // Driven by our custom Winsock TCP/UDP layer

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 92.0f);
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->GravityScale = 0.0f;
	GetCharacterMovement()->SetMovementMode(MOVE_None);
	GetCharacterMovement()->SetComponentTickEnabled(false);

	// Actor-aligned pivot at ground contact level so procedural pitch/roll/squash work cleanly
	VisualPivot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualPivot"));
	VisualPivot->SetupAttachment(GetCapsuleComponent());
	VisualPivot->SetRelativeLocation(FVector(0.0f, 0.0f, -92.0f));

	GetMesh()->SetupAttachment(VisualPivot);
	GetMesh()->SetRelativeLocation(FVector::ZeroVector);
	GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	GetMesh()->SetBoundsScale(2.0f);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	// Guard aura mesh subobject kept hidden (guard stance is conveyed by the animation & HUD)
	GuardAuraMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GuardAuraMesh"));
	GuardAuraMesh->SetupAttachment(GetCapsuleComponent());
	GuardAuraMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GuardAuraMesh->SetCastShadow(false);
	GuardAuraMesh->SetVisibility(false);
	GuardAuraMesh->SetHiddenInGame(true);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 540.0f;
	CameraBoom->SocketOffset = FVector(0.0f, 0.0f, 114.0f);
	CameraBoom->bDoCollisionTest = false; // Guarantees true TPP, never snaps into FPP
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 14.0f;
	CameraBoom->bEnableCameraRotationLag = true;
	CameraBoom->CameraRotationLagSpeed = 14.0f;
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->FieldOfView = 90.0f;

	NameplateText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("NameplateText"));
	NameplateText->SetupAttachment(RootComponent);
	NameplateText->SetRelativeLocation(FVector(0.0f, 0.0f, 128.0f));
	NameplateText->SetHorizontalAlignment(EHTA_Center);
	NameplateText->SetWorldSize(26.0f);
}

void AAnimalBrawlerCharacter::BeginPlay()
{
	Super::BeginPlay();
}

AIcebergArenaActor* AAnimalBrawlerCharacter::GetArenaActor()
{
	if (!CachedArena.IsValid() && GetWorld() != nullptr)
	{
		CachedArena = Cast<AIcebergArenaActor>(UGameplayStatics::GetActorOfClass(GetWorld(), AIcebergArenaActor::StaticClass()));
	}
	return CachedArena.Get();
}

void AAnimalBrawlerCharacter::ConfigurePlayer(int32 InPlayerId, bool bInIsLocalPlayer, EAnimalChoice InAnimal, const FString& InPlayerName, UIceBrawlerGameConfig* InConfig)
{
	NetworkPlayerId = InPlayerId;
	bIsLocalPlayer = bInIsLocalPlayer;
	AnimalChoice = InAnimal;
	PlayerDisplayName = InPlayerName;
	GameConfig = InConfig;

	if (NameplateText != nullptr)
	{
		NameplateText->SetText(FText::FromString(InPlayerName));
		NameplateText->SetVisibility(!bIsLocalPlayer && !InPlayerName.IsEmpty());
	}

	SetActorHiddenInGame(false);
	if (GetCapsuleComponent() != nullptr)
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	InputForward = 0.0f;
	InputRight = 0.0f;
	bSprintHeld = false;
	bJumpHeld = false;
	bDefendHeld = false;
	bPunchQueued = false;
	bKickQueued = false;
	bDodgeQueued = false;

	LoadAnimalMeshAndAnimations();
	bHasTriggeredSeaSplash = false;
	bHasReceivedSnapshot = false;
	CurrentHealth = 100;
	bEliminated = false;
	bSkippedElimAnim = false;
	CurrentServerVel = FVector::ZeroVector;
	PrevServerVel = FVector::ZeroVector;
	CurrentPivotTilt = FRotator::ZeroRotator;
	SquashOffsetZ = 0.0f;
	SquashVelZ = 0.0f;
	CameraShakeAmp = 0.0f;
	if (VisualPivot != nullptr)
	{
		VisualPivot->SetRelativeRotation(FRotator::ZeroRotator);
		VisualPivot->SetRelativeScale3D(FVector(1.0f));
	}
	if (GuardAuraMesh != nullptr)
	{
		GuardAuraMesh->SetVisibility(false);
	}
	PlayStateAnimation(static_cast<uint8>(IceBrawlerNet::EActionState::Idle));
}

void AAnimalBrawlerCharacter::SetLobbyShowcaseMode(bool bPlayFlourish)
{
	if (NameplateText != nullptr)
	{
		NameplateText->SetVisibility(false);
	}
	if (GetCapsuleComponent() != nullptr)
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	SetActorHiddenInGame(false);
	if (bPlayFlourish)
	{
		SquashVelZ = -3.6f;
		if (AIcebergArenaActor* Arena = GetArenaActor())
		{
			Arena->SpawnSnowPuff(FVector(GetActorLocation().X, GetActorLocation().Y, 4.0f), FVector(0.0f, 0.0f, 120.0f), 0.30f);
		}
	}
}

void AAnimalBrawlerCharacter::LoadAnimalMeshAndAnimations()
{
	FString AnimalFolder = TEXT("PolarBear");
	switch (AnimalChoice)
	{
	case EAnimalChoice::PolarBear:   AnimalFolder = TEXT("PolarBear"); break;
	case EAnimalChoice::GrizzlyBear: AnimalFolder = TEXT("GrizzlyBear"); break;
	case EAnimalChoice::ArcticWolf:  AnimalFolder = TEXT("ArcticWolf"); break;
	case EAnimalChoice::ArcticFox:   AnimalFolder = TEXT("ArcticFox"); break;
	case EAnimalChoice::SnowLeopard: AnimalFolder = TEXT("SnowLeopard"); break;
	default: break;
	}

	const FString MeshPath = FString::Printf(TEXT("/Game/Animals/%s/SKM_%s.SKM_%s"), *AnimalFolder, *AnimalFolder, *AnimalFolder);
	if (USkeletalMesh* LoadedMesh = LoadObject<USkeletalMesh>(nullptr, *MeshPath))
	{
		GetMesh()->SetSkeletalMesh(LoadedMesh);
	}

	StateAnimations.Empty();
	const TPair<IceBrawlerNet::EActionState, FString> AnimMap[] = {
		{ IceBrawlerNet::EActionState::Idle,        TEXT("Idle") },
		{ IceBrawlerNet::EActionState::Walk,        TEXT("Walk") },
		{ IceBrawlerNet::EActionState::Run,         TEXT("Run") },
		{ IceBrawlerNet::EActionState::Sprint,      TEXT("Sprint") },
		{ IceBrawlerNet::EActionState::Jump,        TEXT("Jump") },
		{ IceBrawlerNet::EActionState::Punch,       TEXT("Punch") },
		{ IceBrawlerNet::EActionState::Kick,        TEXT("Kick") },
		{ IceBrawlerNet::EActionState::Defend,      TEXT("Defend") },
		{ IceBrawlerNet::EActionState::Dodge,       TEXT("Dodge") },
		{ IceBrawlerNet::EActionState::Fall,        TEXT("Fall") },
		{ IceBrawlerNet::EActionState::Knockdown,   TEXT("Knockdown") },
		{ IceBrawlerNet::EActionState::Recovery,    TEXT("Recovery") },
		{ IceBrawlerNet::EActionState::Eliminated,  TEXT("Elimination") },
	};

	for (const auto& Entry : AnimMap)
	{
		const FString AnimPath = FString::Printf(
			TEXT("/Game/Animals/%s/Animations/A_%s_%s.A_%s_%s"),
			*AnimalFolder, *AnimalFolder, *Entry.Value, *AnimalFolder, *Entry.Value);
		if (UAnimSequence* Seq = LoadObject<UAnimSequence>(nullptr, *AnimPath))
		{
			StateAnimations.Add(static_cast<uint8>(Entry.Key), Seq);
		}
	}
	LastPlayedAnimState = 255;
}

void AAnimalBrawlerCharacter::PlayStateAnimation(uint8 NewState)
{
	if (NewState == LastPlayedAnimState)
	{
		return;
	}
	LastPlayedAnimState = NewState;

	if (TObjectPtr<UAnimSequence>* Found = StateAnimations.Find(NewState))
	{
		if (UAnimSequence* Seq = Found->Get())
		{
			const auto State = static_cast<IceBrawlerNet::EActionState>(NewState);
			const bool bLoop = (State == IceBrawlerNet::EActionState::Idle ||
								State == IceBrawlerNet::EActionState::Walk ||
								State == IceBrawlerNet::EActionState::Run ||
								State == IceBrawlerNet::EActionState::Sprint ||
								State == IceBrawlerNet::EActionState::Defend ||
								State == IceBrawlerNet::EActionState::Fall);
			GetMesh()->PlayAnimation(Seq, bLoop);
			const float FatigueRatio = bIsExhausted
				? 1.0f
				: (CurrentStamina < 25 ? (1.0f - static_cast<float>(CurrentStamina) / 25.0f) * 0.45f : 0.0f);
			const float AnimDurationMul = 1.0f + 0.60f * FatigueRatio;
			if (State == IceBrawlerNet::EActionState::Punch)
			{
				GetMesh()->SetPlayRate(FMath::Clamp(Seq->GetPlayLength() / (0.36f * AnimDurationMul), 0.45f, 3.0f));
			}
			else if (State == IceBrawlerNet::EActionState::Kick)
			{
				GetMesh()->SetPlayRate(FMath::Clamp(Seq->GetPlayLength() / (0.42f * AnimDurationMul), 0.45f, 3.0f));
			}
			else if (State == IceBrawlerNet::EActionState::Idle && bIsExhausted)
			{
				GetMesh()->SetPlayRate(0.75f);
			}
			else
			{
				GetMesh()->SetPlayRate(1.0f);
			}
		}
	}
}

void AAnimalBrawlerCharacter::TriggerImpactFeedback(float Intensity)
{
	const float Clamped = FMath::Clamp(Intensity, 0.1f, 2.0f);
	SquashVelZ = -5.5f * Clamped;
	if (bIsLocalPlayer)
	{
		CameraShakeAmp = FMath::Max(CameraShakeAmp, 14.0f * Clamped);
	}
}

void AAnimalBrawlerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AAnimalBrawlerCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AAnimalBrawlerCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &AAnimalBrawlerCharacter::TurnYaw);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &AAnimalBrawlerCharacter::LookPitch);

	PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Pressed, this, &AAnimalBrawlerCharacter::OnSprintPressed);
	PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Released, this, &AAnimalBrawlerCharacter::OnSprintReleased);
	PlayerInputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &AAnimalBrawlerCharacter::OnJumpPressed);
	PlayerInputComponent->BindAction(TEXT("Jump"), IE_Released, this, &AAnimalBrawlerCharacter::OnJumpReleased);
	PlayerInputComponent->BindAction(TEXT("Punch"), IE_Pressed, this, &AAnimalBrawlerCharacter::OnPunchPressed);
	PlayerInputComponent->BindAction(TEXT("Kick"), IE_Pressed, this, &AAnimalBrawlerCharacter::OnKickPressed);
	PlayerInputComponent->BindAction(TEXT("Defend"), IE_Pressed, this, &AAnimalBrawlerCharacter::OnDefendPressed);
	PlayerInputComponent->BindAction(TEXT("Defend"), IE_Released, this, &AAnimalBrawlerCharacter::OnDefendReleased);
	PlayerInputComponent->BindAction(TEXT("Dodge"), IE_Pressed, this, &AAnimalBrawlerCharacter::OnDodgePressed);
	PlayerInputComponent->BindAction(TEXT("SkipElimination"), IE_Pressed, this, &AAnimalBrawlerCharacter::SkipLocalEliminationAnimation);
}

void AAnimalBrawlerCharacter::MoveForward(float Value) { InputForward = Value; }
void AAnimalBrawlerCharacter::MoveRight(float Value) { InputRight = Value; }
void AAnimalBrawlerCharacter::TurnYaw(float Value) { AddControllerYawInput(Value); }
void AAnimalBrawlerCharacter::LookPitch(float Value) { AddControllerPitchInput(Value); }

void AAnimalBrawlerCharacter::OnSprintPressed() { bSprintHeld = true; }
void AAnimalBrawlerCharacter::OnSprintReleased() { bSprintHeld = false; }
void AAnimalBrawlerCharacter::OnJumpPressed() { bJumpHeld = true; }
void AAnimalBrawlerCharacter::OnJumpReleased() { bJumpHeld = false; }
void AAnimalBrawlerCharacter::OnPunchPressed() { bPunchQueued = true; }
void AAnimalBrawlerCharacter::OnKickPressed() { bKickQueued = true; }
void AAnimalBrawlerCharacter::OnDefendPressed() { bDefendHeld = true; }
void AAnimalBrawlerCharacter::OnDefendReleased() { bDefendHeld = false; }
void AAnimalBrawlerCharacter::OnDodgePressed() { bDodgeQueued = true; }

void AAnimalBrawlerCharacter::SkipLocalEliminationAnimation()
{
	if (bIsLocalPlayer && bEliminated && !bSkippedElimAnim)
	{
		bSkippedElimAnim = true;
		SetActorHiddenInGame(true);
	}
}

void AAnimalBrawlerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!CachedNet.IsValid() && GetGameInstance() != nullptr)
	{
		CachedNet = GetGameInstance()->GetSubsystem<UCustomNetSubsystem>();
	}
	UCustomNetSubsystem* Net = CachedNet.Get();
	if (Net != nullptr && Net->IsConnected())
	{
		if (bIsLocalPlayer && !bEliminated)
		{
			InputSendAccum += DeltaTime;
			constexpr float Step60Hz = 1.0f / 60.0f;
			if (InputSendAccum >= Step60Hz)
			{
				InputSendAccum = FMath::Fmod(InputSendAccum, Step60Hz);
				uint8 Buttons = 0;
				if (bSprintHeld) Buttons |= IceBrawlerNet::BTN_Sprint;
				if (bJumpHeld) Buttons |= IceBrawlerNet::BTN_Jump;
				if (bPunchQueued) Buttons |= IceBrawlerNet::BTN_Punch;
				if (bKickQueued) Buttons |= IceBrawlerNet::BTN_Kick;
				if (bDefendHeld) Buttons |= IceBrawlerNet::BTN_Defend;
				if (bDodgeQueued) Buttons |= IceBrawlerNet::BTN_Dodge;

				const float Yaw = GetControlRotation().Yaw;
				Net->SendGameplayInput(InputForward, InputRight, Yaw, Buttons);

				bPunchQueued = false;
				bKickQueued = false;
				bDodgeQueued = false;
			}
		}

		IceBrawlerNet::FPlayerSnapshot Snap{};
		if (Net->GetInterpolatedSnapshot(static_cast<uint32>(NetworkPlayerId), Snap))
		{
			ApplyServerSnapshot(Snap, DeltaTime);
		}
	}

	// Billboard remote player nameplates toward the local camera so text never renders mirrored/backwards
	if (!bIsLocalPlayer && !bEliminated && NameplateText != nullptr && NameplateText->IsVisible() && GetWorld() != nullptr)
	{
		if (!CachedLocalPC.IsValid())
		{
			CachedLocalPC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
		}
		if (APlayerController* LocalPC = CachedLocalPC.Get())
		{
			if (LocalPC->PlayerCameraManager != nullptr)
			{
				const FVector CamLoc = LocalPC->PlayerCameraManager->GetCameraLocation();
				const FVector PlateLoc = NameplateText->GetComponentLocation();
				FRotator FaceRot = (CamLoc - PlateLoc).Rotation();
				FaceRot.Pitch = 0.0f;
				FaceRot.Roll = 0.0f;
				NameplateText->SetWorldRotation(FaceRot);
			}
		}
	}

	// Update procedural tilt, ice-carving banking, squash-and-stretch, dust, guard aura, and camera feel
	const float Dt = FMath::Min(DeltaTime, 0.05f);
	const float SafeDt = FMath::Max(Dt, 0.008f);
	const FVector Vel2D(CurrentServerVel.X, CurrentServerVel.Y, 0.0f);
	const float Speed2D = Vel2D.Size();
	const FVector ActorFwd = GetActorForwardVector().GetSafeNormal2D();
	const FVector ActorRight = GetActorRightVector().GetSafeNormal2D();
	const float ForwardSpeed = FVector::DotProduct(Vel2D, ActorFwd);
	const float RightSpeed = FVector::DotProduct(Vel2D, ActorRight);

	const float CurYaw = GetActorRotation().Yaw;
	const float YawVelDeg = FMath::UnwindDegrees(CurYaw - PrevVisualYaw) / SafeDt;
	PrevVisualYaw = CurYaw;

	// 1. Scale locomotion playback speed to match actual ice skating speed (and reflect fatigue on idle/walk)
	const auto Action = static_cast<IceBrawlerNet::EActionState>(CurrentActionState);
	if (Action == IceBrawlerNet::EActionState::Walk ||
		Action == IceBrawlerNet::EActionState::Run ||
		Action == IceBrawlerNet::EActionState::Sprint)
	{
		GetMesh()->SetPlayRate(FMath::Clamp(Speed2D / 420.0f, 0.48f, 1.55f));
	}
	else if (Action != IceBrawlerNet::EActionState::Punch &&
			 Action != IceBrawlerNet::EActionState::Kick)
	{
		GetMesh()->SetPlayRate((Action == IceBrawlerNet::EActionState::Idle && bIsExhausted) ? 0.75f : 1.0f);
	}

	// 2. Procedural body lean, ice turn banking & wave-bob tilt
	float TargetPitch = 0.0f;
	float TargetRoll = 0.0f;
	if (bEliminated && GetActorLocation().Z < 20.0f)
	{
		// Rocking with Antarctic waves after plunging into the sea
		const float WaveT = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
		TargetPitch = FMath::Sin(WaveT * 4.8f) * 14.0f;
		TargetRoll = FMath::Cos(WaveT * 3.9f) * 16.0f;
	}
	else if (Action == IceBrawlerNet::EActionState::Knockdown)
	{
		TargetPitch = 16.0f;
	}
	else if (Action == IceBrawlerNet::EActionState::Defend)
	{
		TargetPitch = 7.5f;
	}
	else if (Action == IceBrawlerNet::EActionState::Punch || Action == IceBrawlerNet::EActionState::Kick)
	{
		TargetPitch = -11.0f;
	}
	else
	{
		TargetPitch = -FMath::Clamp(ForwardSpeed / 75.0f, -6.0f, 13.0f);
		if (GetActorLocation().Z > 105.0f || CurrentServerVel.Z < -120.0f)
		{
			TargetPitch += FMath::Clamp(CurrentServerVel.Z * 0.020f, -14.0f, 14.0f);
		}
		TargetRoll = FMath::Clamp(RightSpeed * 0.022f + YawVelDeg * 0.020f, -16.0f, 16.0f);
	}

	CurrentPivotTilt = FMath::RInterpTo(CurrentPivotTilt, FRotator(TargetPitch, 0.0f, TargetRoll), Dt, 14.0f);

	// 3. Spring-damped volume-preserving squash & stretch
	const float SpringForce = -180.0f * SquashOffsetZ - 18.0f * SquashVelZ;
	SquashVelZ += SpringForce * Dt;
	SquashOffsetZ = FMath::Clamp(SquashOffsetZ + SquashVelZ * Dt, -0.22f, 0.25f);
	const float ScaleZ = FMath::Clamp(1.0f + SquashOffsetZ, 0.78f, 1.25f);
	const float ScaleXY = 1.0f / FMath::Sqrt(ScaleZ);

	if (VisualPivot != nullptr)
	{
		VisualPivot->SetRelativeRotation(CurrentPivotTilt);
		VisualPivot->SetRelativeScale3D(FVector(ScaleXY, ScaleXY, ScaleZ));
	}

	// 4. Alternating Left/Right paw snow mist & ice crystal wake during Walk / Run / Sprint / Carve
	const bool bGroundedApprox = (GetActorLocation().Z >= 84.0f && GetActorLocation().Z <= 104.0f);
	if (!bEliminated && bGroundedApprox && Speed2D > 135.0f)
	{
		SnowDustAccum += Dt;
		const bool bSkidding = FMath::Abs(RightSpeed) > 165.0f || Action == IceBrawlerNet::EActionState::Dodge;
		float Interval = 0.25f;
		float PuffScale = 0.16f;
		if (bSkidding || Speed2D >= 680.0f)
		{
			Interval = 0.080f;
			PuffScale = 0.32f;
		}
		else if (Speed2D >= 450.0f)
		{
			Interval = 0.135f;
			PuffScale = 0.23f;
		}
		if (SnowDustAccum >= Interval)
		{
			SnowDustAccum = 0.0f;
			if (AIcebergArenaActor* Arena = GetArenaActor())
			{
				const float FootSide = bLeftFootStepNext ? -18.0f : 18.0f;
				bLeftFootStepNext = !bLeftFootStepNext;
				const FVector FootPos(
					GetActorLocation().X + ActorRight.X * FootSide - ActorFwd.X * 10.0f,
					GetActorLocation().Y + ActorRight.Y * FootSide - ActorFwd.Y * 10.0f,
					0.0f);
				Arena->SpawnSnowPuff(FootPos, Vel2D, PuffScale);
			}
		}
	}

	// 5. Local dynamic camera pitch clamp, FOV, boom distance breathing & impact shake
	if (bIsLocalPlayer)
	{
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (bPendingGameInputMode && !bEliminated && Net != nullptr &&
				Net->GetCurrentPhase() == EGameMatchPhase::Playing &&
				IsLocalPieViewportActive(GetWorld()))
			{
				PC->SetInputMode(FInputModeGameOnly());
				PC->bShowMouseCursor = false;
				bPendingGameInputMode = false;
			}
			if (PC->PlayerCameraManager != nullptr)
			{
				PC->PlayerCameraManager->ViewPitchMin = -72.0f;
				PC->PlayerCameraManager->ViewPitchMax = 12.0f;
			}
			FRotator CtrlRot = PC->GetControlRotation();
			const float NormPitch = FRotator::NormalizeAxis(CtrlRot.Pitch);
			if (NormPitch < -72.0f || NormPitch > 12.0f)
			{
				CtrlRot.Pitch = FMath::Clamp(NormPitch, -72.0f, 12.0f);
				PC->SetControlRotation(CtrlRot);
			}
		}

		const float SpeedRatio = FMath::Clamp((Speed2D - 300.0f) / 560.0f, 0.0f, 1.0f);
		if (FollowCamera != nullptr)
		{
			const float TargetFOV = 90.0f + SpeedRatio * 8.5f;
			FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, TargetFOV, Dt, 8.0f));
		}
		if (CameraBoom != nullptr)
		{
			const float AirBonus = bGroundedApprox ? 0.0f : 35.0f;
			const float TargetArm = 540.0f + SpeedRatio * 68.0f + AirBonus;
			CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, TargetArm, Dt, 7.0f);

			CameraShakeAmp = FMath::FInterpTo(CameraShakeAmp, 0.0f, Dt, 16.0f);
			const float ShakeT = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f) * 52.0f;
			const FVector ShakeOffset(
				FMath::Sin(ShakeT) * CameraShakeAmp * 0.45f,
				FMath::Cos(ShakeT * 1.27f) * CameraShakeAmp * 0.85f,
				FMath::Sin(ShakeT * 1.71f) * CameraShakeAmp);
			CameraBoom->SocketOffset = FVector(0.0f, 0.0f, 114.0f) + ShakeOffset;
		}
	}
}

void AAnimalBrawlerCharacter::ApplyServerSnapshot(const IceBrawlerNet::FPlayerSnapshot& Snap, float DeltaTime)
{
	const int32 OldHealth = CurrentHealth;
	const uint8 OldAction = CurrentActionState;

	CurrentHealth = Snap.Health;
	CurrentStamina = Snap.Stamina;
	bIsExhausted = (Snap.IsExhausted != 0);
	CurrentActionState = Snap.ActionState;
	CurrentServerVel = FVector(Snap.VelX, Snap.VelY, Snap.VelZ);
	PlayStateAnimation(CurrentActionState);

	const bool bWasEliminated = bEliminated;
	bEliminated = (Snap.IsEliminated != 0);
	if (bEliminated && !bWasEliminated)
	{
		if (GetCapsuleComponent() != nullptr)
		{
			GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		if (NameplateText != nullptr)
		{
			NameplateText->SetVisibility(false);
		}
		InputForward = 0.0f;
		InputRight = 0.0f;
		bSprintHeld = false;
		bJumpHeld = false;
		bDefendHeld = false;
		bPunchQueued = false;
		bKickQueued = false;
		bDodgeQueued = false;
		TriggerImpactFeedback(1.25f);
	}
	else if (!bEliminated && bWasEliminated)
	{
		bSkippedElimAnim = false;
		bHasTriggeredSeaSplash = false;
		SetActorHiddenInGame(false);
		if (GetCapsuleComponent() != nullptr)
		{
			GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		}
		if (NameplateText != nullptr)
		{
			NameplateText->SetVisibility(!bIsLocalPlayer && !PlayerDisplayName.IsEmpty());
		}
	}

	TargetServerPos = FVector(Snap.PosX, Snap.PosY, Snap.PosZ);
	TargetServerRot = FRotator(0.0f, Snap.YawDeg, 0.0f);

	// Detect physics state transitions for tactile visual feedback
	if (bHasReceivedSnapshot && !bEliminated)
	{
		// Jump launch burst
		if (PrevServerVel.Z <= 80.0f && CurrentServerVel.Z > 240.0f)
		{
			SquashVelZ = 5.4f;
			if (AIcebergArenaActor* Arena = GetArenaActor())
			{
				Arena->SpawnSnowPuff(FVector(TargetServerPos.X, TargetServerPos.Y, 0.0f), CurrentServerVel, 0.24f);
			}
		}
		// Ground landing squash + snow burst
		if (PrevServerPos.Z > 95.0f && TargetServerPos.Z <= 93.5f && PrevServerVel.Z < -160.0f)
		{
			const float FallRatio = FMath::Clamp(-PrevServerVel.Z / 700.0f, 0.4f, 1.2f);
			SquashVelZ = -5.8f * FallRatio;
			if (bIsLocalPlayer)
			{
				CameraShakeAmp = FMath::Max(CameraShakeAmp, 5.5f * FallRatio);
			}
			if (AIcebergArenaActor* Arena = GetArenaActor())
			{
				Arena->SpawnSnowPuff(FVector(TargetServerPos.X, TargetServerPos.Y, 0.0f), CurrentServerVel, 0.26f);
			}
		}
		// Attack strike punch snap
		if (CurrentActionState != OldAction &&
			(CurrentActionState == static_cast<uint8>(IceBrawlerNet::EActionState::Punch) ||
			 CurrentActionState == static_cast<uint8>(IceBrawlerNet::EActionState::Kick) ||
			 CurrentActionState == static_cast<uint8>(IceBrawlerNet::EActionState::Dodge)))
		{
			SquashVelZ = 3.4f;
		}
		// Incoming damage, heavy knockback, or obstacle/rope collision bounce
		const float SpeedShock = (CurrentServerVel - PrevServerVel).Size2D();
		if (CurrentHealth < OldHealth || SpeedShock > 320.0f)
		{
			TriggerImpactFeedback(CurrentActionState == static_cast<uint8>(IceBrawlerNet::EActionState::Knockdown) ? 1.4f : 0.85f);
		}
		else if (SpeedShock > 210.0f && TargetServerPos.Z >= 78.0f)
		{
			TriggerImpactFeedback(0.45f);
			if (AIcebergArenaActor* Arena = GetArenaActor())
			{
				Arena->SpawnSnowPuff(FVector(TargetServerPos.X, TargetServerPos.Y, 0.0f), CurrentServerVel, 0.20f);
			}
		}
	}

	// Trigger ocean splash burst when the falling fighter plunges into the Antarctic sea
	if (!bHasTriggeredSeaSplash && (TargetServerPos.Z <= -95.0f || (bEliminated && TargetServerPos.Z < -40.0f)))
	{
		bHasTriggeredSeaSplash = true;
		if (AIcebergArenaActor* Arena = GetArenaActor())
		{
			Arena->SpawnWaterSplash(FVector(TargetServerPos.X, TargetServerPos.Y, IceBrawlerNet::SEA_SURFACE_Z_CM));
		}
	}

	// Hide sunken eliminated actors completely once beneath the sea surface
	if (bEliminated && Snap.PosZ <= -250.0f && !IsHidden())
	{
		SetActorHiddenInGame(true);
	}

	PrevServerPos = TargetServerPos;
	PrevServerVel = CurrentServerVel;

	if (!bHasReceivedSnapshot || FVector::DistSquared(GetActorLocation(), TargetServerPos) > (600.0f * 600.0f))
	{
		bHasReceivedSnapshot = true;
		PrevVisualYaw = Snap.YawDeg;
		SetActorLocationAndRotation(TargetServerPos, TargetServerRot);
		return;
	}

	const float PosInterpSpeed = bIsLocalPlayer ? 42.0f : 28.0f;
	const FVector InterpPos = FMath::VInterpTo(GetActorLocation(), TargetServerPos, DeltaTime, PosInterpSpeed);
	const FRotator InterpRot = FMath::RInterpTo(GetActorRotation(), TargetServerRot, DeltaTime, 24.0f);
	SetActorLocationAndRotation(InterpPos, InterpRot);
}
