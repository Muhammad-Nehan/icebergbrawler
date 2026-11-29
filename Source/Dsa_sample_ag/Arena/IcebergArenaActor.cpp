#include "IcebergArenaActor.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpression.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AIcebergArenaActor::AIcebergArenaActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> ArenaFinder(TEXT("/Game/Environment/Arena/SM_IcebergArena.SM_IcebergArena"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SeaMeshFinder(TEXT("/Game/Environment/Arena/SM_ArcticSea.SM_ArcticSea"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BergSpireFinder(TEXT("/Game/Environment/Arena/SM_AntarcticBerg_Spire.SM_AntarcticBerg_Spire"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BergTabularFinder(TEXT("/Game/Environment/Arena/SM_AntarcticBerg_Tabular.SM_AntarcticBerg_Tabular"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BergRidgeFinder(TEXT("/Game/Environment/Arena/SM_AntarcticBerg_Ridge.SM_AntarcticBerg_Ridge"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FloeMeshFinder(TEXT("/Game/Environment/Arena/SM_IceFloe.SM_IceFloe"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMeshFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMeshFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LiveOceanMatFinder(TEXT("/Game/Environment/Arena/Materials/M_ArcticOcean_Live.M_ArcticOcean_Live"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FallbackOceanMatFinder(TEXT("/Game/Materials/M_ArcticOcean.M_ArcticOcean"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SnowMatFinder(TEXT("/Game/Environment/Arena/Materials/M_Arena_Snow.M_Arena_Snow"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> IceRingMatFinder(TEXT("/Game/Environment/Arena/Materials/M_Arena_IceRing.M_Arena_IceRing"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> IceCliffMatFinder(TEXT("/Game/Environment/Arena/Materials/M_Arena_IceCliff.M_Arena_IceCliff"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicShapeMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	SphereSplashMesh = SphereMeshFinder.Object;
	CylinderSplashMesh = CylinderMeshFinder.Object;
	FloeMesh = FloeMeshFinder.Succeeded() ? FloeMeshFinder.Object : CylinderMeshFinder.Object;
	BergSpireMesh = BergSpireFinder.Succeeded() ? BergSpireFinder.Object : FloeMesh;
	BergTabularMesh = BergTabularFinder.Succeeded() ? BergTabularFinder.Object : FloeMesh;
	BergRidgeMesh = BergRidgeFinder.Succeeded() ? BergRidgeFinder.Object : FloeMesh;

	SnowMat = SnowMatFinder.Object;
	IceRingMat = IceRingMatFinder.Object;
	IceCliffMat = IceCliffMatFinder.Succeeded() ? IceCliffMatFinder.Object : IceRingMatFinder.Object;
	SplashMatWhite = SnowMatFinder.Succeeded() ? SnowMatFinder.Object : BasicShapeMatFinder.Object;
	SplashMatFoam = IceRingMatFinder.Succeeded() ? IceRingMatFinder.Object : BasicShapeMatFinder.Object;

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
	if (SeaMeshFinder.Succeeded())
	{
		SeawaterMesh->SetStaticMesh(SeaMeshFinder.Object);
		SeawaterMesh->SetRelativeScale3D(FVector(1.0f, 1.0f, 1.0f));
	}
	else if (PlaneMesh.Succeeded())
	{
		SeawaterMesh->SetStaticMesh(PlaneMesh.Object);
		SeawaterMesh->SetRelativeScale3D(FVector(650.0f, 650.0f, 1.0f));
	}
	if (LiveOceanMatFinder.Succeeded())
	{
		SeawaterMesh->SetMaterial(0, LiveOceanMatFinder.Object);
	}
	else if (FallbackOceanMatFinder.Succeeded())
	{
		SeawaterMesh->SetMaterial(0, FallbackOceanMatFinder.Object);
	}
	SeawaterMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -140.0f));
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
		TorchLights.Add(TorchLight);
	}
}

void AIcebergArenaActor::RefreshImportedAssets()
{
	if (UStaticMesh* LoadedSea = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Environment/Arena/SM_ArcticSea.SM_ArcticSea")))
	{
		if (SeawaterMesh != nullptr)
		{
			SeawaterMesh->SetStaticMesh(LoadedSea);
			SeawaterMesh->SetRelativeScale3D(FVector(1.0f, 1.0f, 1.0f));
		}
	}
	if (UMaterialInterface* LoadedOceanMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Arena/Materials/M_ArcticOcean_Live.M_ArcticOcean_Live")))
	{
		if (SeawaterMesh != nullptr)
		{
			SeawaterMesh->SetMaterial(0, LoadedOceanMat);
		}
	}

	if (UStaticMesh* LoadedFloe = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Environment/Arena/SM_IceFloe.SM_IceFloe")))
	{
		FloeMesh = LoadedFloe;
	}
	if (UStaticMesh* LoadedSpire = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Environment/Arena/SM_AntarcticBerg_Spire.SM_AntarcticBerg_Spire")))
	{
		BergSpireMesh = LoadedSpire;
	}
	if (UStaticMesh* LoadedTabular = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Environment/Arena/SM_AntarcticBerg_Tabular.SM_AntarcticBerg_Tabular")))
	{
		BergTabularMesh = LoadedTabular;
	}
	if (UStaticMesh* LoadedRidge = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Environment/Arena/SM_AntarcticBerg_Ridge.SM_AntarcticBerg_Ridge")))
	{
		BergRidgeMesh = LoadedRidge;
	}

	if (UMaterialInterface* LoadedSnow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Arena/Materials/M_Arena_Snow.M_Arena_Snow")))
	{
		SnowMat = LoadedSnow;
	}
	if (UMaterialInterface* LoadedIceRing = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Arena/Materials/M_Arena_IceRing.M_Arena_IceRing")))
	{
		IceRingMat = LoadedIceRing;
	}
	if (UMaterialInterface* LoadedIceCliff = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Arena/Materials/M_Arena_IceCliff.M_Arena_IceCliff")))
	{
		IceCliffMat = LoadedIceCliff;
	}
}

bool AIcebergArenaActor::ConnectMaterialWorldPositionOffset(UMaterial* Material, UMaterialExpression* Expression)
{
#if WITH_EDITOR
	if (Material == nullptr || Expression == nullptr)
	{
		return false;
	}
	FExpressionInput* Input = Material->GetExpressionInputForProperty(MP_WorldPositionOffset);
	if (Input == nullptr)
	{
		return false;
	}
	Input->Connect(0, Expression);
	Material->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}

bool AIcebergArenaActor::HasMaterialWorldPositionOffset(UMaterial* Material)
{
#if WITH_EDITOR
	if (Material == nullptr)
	{
		return false;
	}
	const FExpressionInput* Input = Material->GetExpressionInputForProperty(MP_WorldPositionOffset);
	return Input != nullptr && Input->Expression != nullptr;
#else
	return false;
#endif
}

void AIcebergArenaActor::BeginPlay()
{
	Super::BeginPlay();

	RefreshImportedAssets();

	// Prepare bright foam/droplet materials if engine basic material is used as fallback
	if (UMaterialInterface* BaseMat = SplashMatWhite.Get())
	{
		if (UMaterialInstanceDynamic* WhiteDMI = UMaterialInstanceDynamic::Create(BaseMat, this))
		{
			WhiteDMI->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.92f, 0.97f, 1.0f, 1.0f));
			SplashMatWhite = WhiteDMI;
		}
	}
	if (UMaterialInterface* BaseFoam = SplashMatFoam.Get())
	{
		if (UMaterialInstanceDynamic* FoamDMI = UMaterialInstanceDynamic::Create(BaseFoam, this))
		{
			FoamDMI->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.55f, 0.88f, 1.0f, 1.0f));
			SplashMatFoam = FoamDMI;
		}
	}

	BuildOuterIceFloes();
}

void AIcebergArenaActor::SpawnBergPlacement(
	UStaticMesh* MeshAsset,
	float AngleRad,
	float Dist,
	float YawDeg,
	float ScaleXY,
	float ScaleZ,
	float MassFactor,
	bool bCastShadow,
	bool bIsFallback)
{
	if (MeshAsset == nullptr)
	{
		return;
	}

	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
	Comp->SetStaticMesh(MeshAsset);
	if (!bIsFallback)
	{
		const int32 NumMats = Comp->GetNumMaterials();
		if (NumMats > 0 && SnowMat != nullptr) Comp->SetMaterial(0, SnowMat.Get());
		if (NumMats > 1 && IceRingMat != nullptr) Comp->SetMaterial(1, IceRingMat.Get());
		if (NumMats > 2 && IceCliffMat != nullptr) Comp->SetMaterial(2, IceCliffMat.Get());
	}
	else if (SnowMat != nullptr)
	{
		Comp->SetMaterial(0, SnowMat.Get());
	}

	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetCastShadow(bCastShadow);
	Comp->SetupAttachment(Root);
	Comp->RegisterComponent();

	const FVector BaseLoc(FMath::Cos(AngleRad) * Dist, FMath::Sin(AngleRad) * Dist, -140.0f);
	Comp->SetRelativeLocation(BaseLoc);
	Comp->SetRelativeRotation(FRotator(0.0f, YawDeg, 0.0f));
	Comp->SetRelativeScale3D(FVector(ScaleXY, ScaleXY * (0.86f + 0.14f * FMath::Abs(FMath::Sin(AngleRad * 3.0f))), ScaleZ));

	FFloatingIceBerg Berg;
	Berg.Mesh = Comp;
	Berg.BaseLocation = BaseLoc;
	Berg.BaseYawDeg = YawDeg;
	// Project spatial position along primary wave directions so neighboring bergs rock asynchronously
	Berg.BobPhaseA = BaseLoc.X * 0.0021f + BaseLoc.Y * 0.0009f;
	Berg.BobPhaseB = BaseLoc.X * -0.0013f + BaseLoc.Y * 0.0024f;
	Berg.WaveSpeedScale = FMath::Clamp(1.22f - MassFactor * 0.58f, 0.42f, 1.30f);
	Berg.BobAmplitude = FMath::Lerp(14.0f, 6.5f, MassFactor);
	Berg.TiltAmplitude = FMath::Lerp(3.1f, 0.75f, MassFactor);
	Berg.YawDriftAmp = FMath::Lerp(2.4f, 0.65f, MassFactor);
	FloatingIceFloes.Add(Berg);
}

void AIcebergArenaActor::BuildOuterIceFloes()
{
	UStaticMesh* Variants[4] = {
		BergSpireMesh.Get(),
		BergTabularMesh.Get(),
		BergRidgeMesh.Get(),
		FloeMesh.Get()
	};

	const auto IsCylinder = [this](UStaticMesh* M) -> bool {
		return CylinderSplashMesh != nullptr && M == CylinderSplashMesh.Get();
	};

	// 1. Near visibility ring (r = 2250..3800 cm): 12 small bergs & weathered pack-ice floes clearly seen in gameplay
	struct FNearSpec { float AngleDeg; float Dist; int32 Kind; float Scale; float Yaw; };
	const FNearSpec NearSpecs[12] = {
		{   8.0f, 2380.0f, 3, 1.15f,  25.0f },
		{  36.0f, 2850.0f, 0, 0.62f,  74.0f },
		{  68.0f, 2480.0f, 3, 0.92f, 130.0f },
		{  97.0f, 3260.0f, 1, 0.78f,  15.0f },
		{ 128.0f, 2520.0f, 3, 1.08f, 210.0f },
		{ 159.0f, 3480.0f, 2, 0.76f,  95.0f },
		{ 194.0f, 2340.0f, 3, 0.96f, 305.0f },
		{ 222.0f, 3120.0f, 0, 0.68f, 165.0f },
		{ 256.0f, 2650.0f, 3, 1.22f,  42.0f },
		{ 288.0f, 3620.0f, 1, 0.86f, 250.0f },
		{ 319.0f, 2420.0f, 3, 0.88f, 118.0f },
		{ 344.0f, 3380.0f, 2, 0.72f, 332.0f },
	};
	for (const FNearSpec& S : NearSpecs)
	{
		UStaticMesh* Mesh = Variants[S.Kind];
		const bool bCyl = IsCylinder(Mesh);
		const float ScXY = bCyl ? (S.Scale * 2.1f) : S.Scale;
		const float ScZ = bCyl ? 0.42f : (S.Scale * (S.Kind == 3 ? 1.0f : 0.94f));
		const float Mass = (S.Kind == 3) ? 0.12f : 0.35f;
		SpawnBergPlacement(Mesh, FMath::DegreesToRadians(S.AngleDeg), S.Dist, S.Yaw, ScXY, ScZ, Mass, true, bCyl);
	}

	// 2. Mid Antarctic seascape ring (r = 4200..7800 cm): 10 sculpted medium glacier bergs
	const int32 MidOrder[10] = { 1, 0, 2, 1, 0, 2, 0, 1, 2, 3 };
	for (int32 i = 0; i < 10; ++i)
	{
		const float AngleDeg = 18.0f + static_cast<float>(i) * 36.0f + ((i % 2 == 0) ? 7.5f : -6.0f);
		const float Dist = 4250.0f + static_cast<float>((i * 887) % 3450);
		const float Yaw = static_cast<float>((i * 67 + 19) % 360);
		const int32 Kind = MidOrder[i];
		UStaticMesh* Mesh = Variants[Kind];
		const bool bCyl = IsCylinder(Mesh);
		const float BaseSc = 1.25f + 0.22f * static_cast<float>(i % 4);
		const float ScXY = bCyl ? (BaseSc * 2.4f) : BaseSc;
		const float ScZ = bCyl ? 0.55f : (BaseSc * (0.88f + 0.08f * (i % 3)));
		SpawnBergPlacement(Mesh, FMath::DegreesToRadians(AngleDeg), Dist, Yaw, ScXY, ScZ, 0.65f, true, bCyl);
	}

	// 3. Horizon Antarctic glacier ring (r = 8600..15500 cm): 8 towering distant bergs framing the sky
	const int32 FarOrder[8] = { 0, 1, 2, 0, 1, 2, 1, 0 };
	for (int32 i = 0; i < 8; ++i)
	{
		const float AngleDeg = 5.0f + static_cast<float>(i) * 45.0f + ((i % 2 == 0) ? -9.0f : 8.0f);
		const float Dist = 8800.0f + static_cast<float>((i * 1571) % 6400);
		const float Yaw = static_cast<float>((i * 83 + 41) % 360);
		UStaticMesh* Mesh = Variants[FarOrder[i]];
		const bool bCyl = IsCylinder(Mesh);
		const float BaseSc = 2.35f + 0.38f * static_cast<float>(i % 4);
		const float ScXY = bCyl ? (BaseSc * 2.5f) : BaseSc;
		const float ScZ = bCyl ? 0.80f : (BaseSc * (0.95f + 0.12f * (i % 3)));
		SpawnBergPlacement(Mesh, FMath::DegreesToRadians(AngleDeg), Dist, Yaw, ScXY, ScZ, 0.92f, false, bCyl);
	}
}

void AIcebergArenaActor::SpawnWaterSplash(const FVector& WaterLocation)
{
	if (SphereSplashMesh == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	const FVector Origin(WaterLocation.X, WaterLocation.Y, -138.0f);

	// 1. Dual staggered expanding white foam rings on the water surface
	if (CylinderSplashMesh != nullptr)
	{
		for (int32 r = 0; r < 2; ++r)
		{
			UStaticMeshComponent* RingComp = NewObject<UStaticMeshComponent>(this);
			RingComp->SetStaticMesh(CylinderSplashMesh.Get());
			UMaterialInterface* RingMat = (r == 0) ? SplashMatWhite.Get() : SplashMatFoam.Get();
			if (RingMat != nullptr)
			{
				RingComp->SetMaterial(0, RingMat);
			}
			RingComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			RingComp->SetCastShadow(false);
			RingComp->SetupAttachment(Root);
			RingComp->RegisterComponent();
			RingComp->SetWorldLocation(Origin + FVector(0.0f, 0.0f, 2.5f - static_cast<float>(r) * 1.2f));
			const float InitSc = (r == 0) ? 0.55f : 0.85f;
			RingComp->SetWorldScale3D(FVector(InitSc, InitSc, 0.05f));

			FSplashParticle RingP;
			RingP.Mesh = RingComp;
			RingP.Velocity = FVector::ZeroVector;
			RingP.ElapsedSec = 0.0f;
			RingP.DurationSec = (r == 0) ? 0.95f : 1.35f;
			RingP.BaseScale = InitSc;
			RingP.RingExpandRate = (r == 0) ? 2.6f : 3.9f;
			RingP.bIsFoamRing = true;
			ActiveSplashes.Add(RingP);
		}
	}

	// 2. Burst of 22 multi-sized icy water droplets arcing up and plunging back down
	const int32 NumDrops = 22;
	for (int32 i = 0; i < NumDrops; ++i)
	{
		UStaticMeshComponent* Drop = NewObject<UStaticMeshComponent>(this);
		Drop->SetStaticMesh(SphereSplashMesh.Get());
		UMaterialInterface* DropMat = (i % 3 == 0 && SplashMatFoam != nullptr) ? SplashMatFoam.Get() : SplashMatWhite.Get();
		if (DropMat != nullptr)
		{
			Drop->SetMaterial(0, DropMat);
		}
		Drop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Drop->SetCastShadow(false);
		Drop->SetupAttachment(Root);
		Drop->RegisterComponent();
		Drop->SetWorldLocation(Origin);

		const float Ang = (2.0f * PI * static_cast<float>(i) / static_cast<float>(NumDrops)) + 0.13f * static_cast<float>(i % 5);
		const float OutSpeed = 115.0f + 48.0f * static_cast<float>(i % 5);
		const float UpSpeed = 320.0f + 78.0f * static_cast<float>(i % 4);
		const float Scale = 0.16f + 0.075f * static_cast<float>(i % 4);
		Drop->SetWorldScale3D(FVector(Scale));

		FSplashParticle P;
		P.Mesh = Drop;
		P.Velocity = FVector(FMath::Cos(Ang) * OutSpeed, FMath::Sin(Ang) * OutSpeed, UpSpeed);
		P.ElapsedSec = 0.0f;
		P.DurationSec = 0.80f + 0.12f * static_cast<float>(i % 4);
		P.BaseScale = Scale;
		P.bIsFoamRing = false;
		ActiveSplashes.Add(P);
	}
}

void AIcebergArenaActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	ElapsedAnimSec += DeltaTime;

	// 1. Subtle warm firelight flicker on the 6 perimeter torches
	for (int32 i = 0; i < TorchLights.Num(); ++i)
	{
		if (UPointLightComponent* Light = TorchLights[i].Get())
		{
			const float Phase = ElapsedAnimSec * 7.5f + static_cast<float>(i) * 1.7f;
			const float Wave = 0.5f * FMath::Sin(Phase) + 0.35f * FMath::Sin(Phase * 2.3f + 0.8f);
			Light->SetIntensity(3500.0f + Wave * 650.0f);
		}
	}

	// 2. Non-uniform multi-frequency compound ocean swell on floating Antarctic bergs & floes
	for (const FFloatingIceBerg& Berg : FloatingIceFloes)
	{
		if (UStaticMeshComponent* Comp = Berg.Mesh.Get())
		{
			const float T1 = ElapsedAnimSec * 0.92f * Berg.WaveSpeedScale + Berg.BobPhaseA;
			const float T2 = ElapsedAnimSec * 1.47f * Berg.WaveSpeedScale + Berg.BobPhaseB;
			const float T3 = ElapsedAnimSec * 0.41f * Berg.WaveSpeedScale + Berg.BobPhaseA * 0.6f;

			const float ZOff = (0.58f * FMath::Sin(T1) + 0.28f * FMath::Sin(T2) + 0.14f * FMath::Cos(T3)) * Berg.BobAmplitude;
			const float Pitch = (0.65f * FMath::Cos(T1 * 0.93f) + 0.35f * FMath::Sin(T2 * 1.11f)) * Berg.TiltAmplitude;
			const float Roll = (0.62f * FMath::Sin(T2 * 0.87f + 0.9f) + 0.38f * FMath::Cos(T3 * 1.24f)) * Berg.TiltAmplitude;
			const float YawOff = FMath::Sin(T3 * 0.72f + Berg.BobPhaseB) * Berg.YawDriftAmp;

			Comp->SetRelativeLocation(Berg.BaseLocation + FVector(0.0f, 0.0f, ZOff));
			Comp->SetRelativeRotation(FRotator(Pitch, Berg.BaseYawDeg + YawOff, Roll));
		}
	}

	// 3. Animate & clean up water splash droplets / foam rings
	for (int32 i = ActiveSplashes.Num() - 1; i >= 0; --i)
	{
		FSplashParticle& P = ActiveSplashes[i];
		P.ElapsedSec += DeltaTime;
		const float Alpha = FMath::Clamp(P.ElapsedSec / P.DurationSec, 0.0f, 1.0f);

		if (P.Mesh == nullptr || Alpha >= 1.0f)
		{
			if (P.Mesh != nullptr)
			{
				P.Mesh->DestroyComponent();
			}
			ActiveSplashes.RemoveAtSwap(i);
			continue;
		}

		if (P.bIsFoamRing)
		{
			const float RadiusScale = P.BaseScale + Alpha * P.RingExpandRate;
			const float ThickScale = FMath::Lerp(0.06f, 0.004f, Alpha);
			P.Mesh->SetWorldScale3D(FVector(RadiusScale, RadiusScale, ThickScale));
		}
		else
		{
			P.Velocity.Z -= 1150.0f * DeltaTime;
			const FVector NewLoc = P.Mesh->GetComponentLocation() + P.Velocity * DeltaTime;
			P.Mesh->SetWorldLocation(NewLoc);
			const float CurScale = P.BaseScale * (1.0f - Alpha * 0.85f);
			P.Mesh->SetWorldScale3D(FVector(FMath::Max(0.02f, CurScale)));
		}
	}
}

FTransform AIcebergArenaActor::GetSpawnTransform(int32 SpawnIndex) const
{
	const float AngleRad = (2.0f * PI * static_cast<float>(SpawnIndex % 5)) / 5.0f;
	const float Radius = 950.0f;
	const FVector Loc(FMath::Cos(AngleRad) * Radius, FMath::Sin(AngleRad) * Radius, 92.0f);
	const FRotator Rot(0.0f, FMath::RadiansToDegrees(AngleRad) + 180.0f, 0.0f);
	return FTransform(Rot, Loc);
}
