#include "AnimalBrawlerCharacter.h"
#include "Arena/IcebergArenaActor.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"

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

	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -92.0f));
	GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 540.0f;
	CameraBoom->SocketOffset = FVector(0.0f, 0.0f, 110.0f);
	CameraBoom->bDoCollisionTest = false; // Guarantees true TPP, never snaps into FPP
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 12.0f;
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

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
	}

	LoadAnimalMeshAndAnimations();
	bHasTriggeredSeaSplash = false;
	bHasReceivedSnapshot = false;
	PlayStateAnimation(static_cast<uint8>(IceBrawlerNet::EActionState::Idle));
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
		}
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

	UCustomNetSubsystem* Net = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCustomNetSubsystem>() : nullptr;
	if (Net != nullptr && Net->IsConnected())
	{
		if (bIsLocalPlayer && !bEliminated)
		{
			InputSendAccum += DeltaTime;
			if (InputSendAccum >= (1.0f / 60.0f))
			{
				InputSendAccum = 0.0f;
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
}

void AAnimalBrawlerCharacter::ApplyServerSnapshot(const IceBrawlerNet::FPlayerSnapshot& Snap, float DeltaTime)
{
	CurrentHealth = Snap.Health;
	CurrentActionState = Snap.ActionState;
	PlayStateAnimation(CurrentActionState);

	const bool bWasEliminated = bEliminated;
	bEliminated = (Snap.IsEliminated != 0);
	if (bEliminated && !bWasEliminated)
	{
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	else if (!bEliminated && bWasEliminated)
	{
		bSkippedElimAnim = false;
		bHasTriggeredSeaSplash = false;
		SetActorHiddenInGame(false);
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}

	TargetServerPos = FVector(Snap.PosX, Snap.PosY, Snap.PosZ);
	TargetServerRot = FRotator(0.0f, Snap.YawDeg, 0.0f);

	// Trigger ocean splash burst when the falling fighter plunges into the arctic sea
	if (!bHasTriggeredSeaSplash && (TargetServerPos.Z <= -95.0f || (bEliminated && TargetServerPos.Z < -40.0f)))
	{
		bHasTriggeredSeaSplash = true;
		if (!CachedArena.IsValid() && GetWorld() != nullptr)
		{
			CachedArena = Cast<AIcebergArenaActor>(UGameplayStatics::GetActorOfClass(GetWorld(), AIcebergArenaActor::StaticClass()));
		}
		if (CachedArena.IsValid())
		{
			CachedArena->SpawnWaterSplash(FVector(TargetServerPos.X, TargetServerPos.Y, IceBrawlerNet::SEA_SURFACE_Z_CM));
		}
	}

	if (!bHasReceivedSnapshot)
	{
		bHasReceivedSnapshot = true;
		SetActorLocationAndRotation(TargetServerPos, TargetServerRot);
		return;
	}

	const float Alpha = FMath::Clamp(DeltaTime * 20.0f, 0.0f, 1.0f);
	const FVector InterpPos = FMath::Lerp(GetActorLocation(), TargetServerPos, Alpha);
	const FRotator InterpRot = FQuat::Slerp(GetActorQuat(), TargetServerRot.Quaternion(), Alpha).Rotator();
	SetActorLocationAndRotation(InterpPos, InterpRot);
}
