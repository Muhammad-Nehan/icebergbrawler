#include "IcebergArenaActor.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AIcebergArenaActor::AIcebergArenaActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> ArenaFinder(TEXT("/Game/Environment/Arena/SM_IcebergArena.SM_IcebergArena"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> OceanMatFinder(TEXT("/Game/Materials/M_ArcticOcean.M_ArcticOcean"));

	ArenaMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArenaMesh"));
	ArenaMesh->SetupAttachment(Root);
	if (ArenaFinder.Succeeded())
	{
		ArenaMesh->SetStaticMesh(ArenaFinder.Object);
	}
	ArenaMesh->SetRelativeLocation(FVector::ZeroVector);
	ArenaMesh->SetRelativeScale3D(FVector(1.0f, 1.0f, 1.0f));
	ArenaMesh->SetCollisionProfileName(TEXT("BlockAll"));

	SeawaterMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SeawaterMesh"));
	SeawaterMesh->SetupAttachment(Root);
	if (PlaneMesh.Succeeded())
	{
		SeawaterMesh->SetStaticMesh(PlaneMesh.Object);
	}
	if (OceanMatFinder.Succeeded())
	{
		SeawaterMesh->SetMaterial(0, OceanMatFinder.Object);
	}
	SeawaterMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -140.0f));
	SeawaterMesh->SetRelativeScale3D(FVector(450.0f, 450.0f, 1.0f));
	SeawaterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Warm torch lights matching the 6 Blender torch positions
	const float TorchAnglesDeg[6] = { -65.0f, -20.0f, 25.0f, 70.0f, 120.0f, 200.0f };
	for (int32 i = 0; i < 6; ++i)
	{
		UPointLightComponent* TorchLight = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("TorchLight_%d"), i));
		TorchLight->SetupAttachment(Root);
		const float Rad = FMath::DegreesToRadians(TorchAnglesDeg[i]);
		TorchLight->SetRelativeLocation(FVector(FMath::Cos(Rad) * 1320.0f, FMath::Sin(Rad) * 1320.0f, 195.0f));
		TorchLight->SetIntensity(3500.0f);
		TorchLight->SetAttenuationRadius(750.0f);
		TorchLight->SetLightColor(FLinearColor(1.0f, 0.58f, 0.22f));
		TorchLight->SetCastShadows(false);
	}
}

void AIcebergArenaActor::BeginPlay()
{
	Super::BeginPlay();
}

FTransform AIcebergArenaActor::GetSpawnTransform(int32 SpawnIndex) const
{
	const float AngleRad = (2.0f * PI * static_cast<float>(SpawnIndex % 5)) / 5.0f;
	const float Radius = 950.0f;
	const FVector Loc(FMath::Cos(AngleRad) * Radius, FMath::Sin(AngleRad) * Radius, 92.0f);
	const FRotator Rot(0.0f, FMath::RadiansToDegrees(AngleRad) + 180.0f, 0.0f);
	return FTransform(Rot, Loc);
}
