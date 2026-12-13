#include "IcebergArenaActor.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpression.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/EngineVersionComparison.h"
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
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMeshFinder(TEXT("/Engine/BasicShapes/Cone.Cone"));

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> AntarcticOceanMatFinder(TEXT("/Game/Environment/Arena/Materials/M_ArcticOcean_Antarctic.M_ArcticOcean_Antarctic"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FallbackOceanMatFinder(TEXT("/Game/Materials/M_ArcticOcean.M_ArcticOcean"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SnowMatFinder(TEXT("/Game/Environment/Arena/Materials/M_Arena_Snow.M_Arena_Snow"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> IceRingMatFinder(TEXT("/Game/Environment/Arena/Materials/M_Arena_IceRing.M_Arena_IceRing"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> IceCliffMatFinder(TEXT("/Game/Environment/Arena/Materials/M_Arena_IceCliff.M_Arena_IceCliff"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SnowMistMatFinder(TEXT("/Game/Environment/Arena/Materials/M_FX_SnowMist.M_FX_SnowMist"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicShapeMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SkySphereFinder(TEXT("/Engine/EngineSky/SM_SkySphere.SM_SkySphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CloudDomeMatFinder(TEXT("/Game/Environment/Arena/Materials/M_ArcticCloudDome.M_ArcticCloudDome"));

	SphereSplashMesh = SphereMeshFinder.Object;
	CylinderSplashMesh = CylinderMeshFinder.Object;
	PlaneSplashMesh = PlaneMesh.Object;
	ConeSplashMesh = ConeMeshFinder.Object;
	FloeMesh = FloeMeshFinder.Succeeded() ? FloeMeshFinder.Object : CylinderMeshFinder.Object;
	BergSpireMesh = BergSpireFinder.Succeeded() ? BergSpireFinder.Object : FloeMesh;
	BergTabularMesh = BergTabularFinder.Succeeded() ? BergTabularFinder.Object : FloeMesh;
	BergRidgeMesh = BergRidgeFinder.Succeeded() ? BergRidgeFinder.Object : FloeMesh;

	SnowMat = SnowMatFinder.Object;
	IceRingMat = IceRingMatFinder.Object;
	IceCliffMat = IceCliffMatFinder.Succeeded() ? IceCliffMatFinder.Object : IceRingMatFinder.Object;
	GlacierSnowMat = SnowMat;
	GlacierIceMat = IceRingMat;
	GlacierCliffMat = IceCliffMat;
	SplashMatWhite = SnowMatFinder.Succeeded() ? SnowMatFinder.Object : BasicShapeMatFinder.Object;
	SplashMatFoam = IceRingMatFinder.Succeeded() ? IceRingMatFinder.Object : BasicShapeMatFinder.Object;
	SnowMistMat = SnowMistMatFinder.Succeeded() ? SnowMistMatFinder.Object : SplashMatWhite;
	SkySphereMesh = SkySphereFinder.Object;
	CloudDomeMat = CloudDomeMatFinder.Object;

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
	if (AntarcticOceanMatFinder.Succeeded())
	{
		SeawaterMesh->SetMaterial(0, AntarcticOceanMatFinder.Object);
	}
	else if (FallbackOceanMatFinder.Succeeded())
	{
		SeawaterMesh->SetMaterial(0, FallbackOceanMatFinder.Object);
	}
	SeawaterMesh->SetBoundsScale(2.5f);
	SeawaterMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -140.0f));
	SeawaterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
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
	if (UMaterialInterface* LoadedAntarcticMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Arena/Materials/M_ArcticOcean_Antarctic.M_ArcticOcean_Antarctic")))
	{
		if (SeawaterMesh != nullptr)
		{
			SeawaterMesh->SetMaterial(0, LoadedAntarcticMat);
			SeawaterMesh->SetBoundsScale(2.5f);
		}
	}
	else if (UMaterialInterface* LoadedOceanMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Arena/Materials/M_ArcticOcean_Live.M_ArcticOcean_Live")))
	{
		if (SeawaterMesh != nullptr)
		{
			SeawaterMesh->SetMaterial(0, LoadedOceanMat);
			SeawaterMesh->SetBoundsScale(2.5f);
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

	if (UMaterialInterface* LoadedGSnow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Arena/Materials/M_Glacier_Snow.M_Glacier_Snow")))
	{
		GlacierSnowMat = LoadedGSnow;
	}
	if (UMaterialInterface* LoadedGIce = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Arena/Materials/M_Glacier_Ice.M_Glacier_Ice")))
	{
		GlacierIceMat = LoadedGIce;
	}
	if (UMaterialInterface* LoadedGCliff = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Arena/Materials/M_Glacier_Cliff.M_Glacier_Cliff")))
	{
		GlacierCliffMat = LoadedGCliff;
	}
	if (UMaterialInterface* LoadedMist = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Arena/Materials/M_FX_SnowMist.M_FX_SnowMist")))
	{
		SnowMistMat = LoadedMist;
	}

	// Re-apply latest glacier/floe assets & materials onto already-constructed floating berg components
	if (!FloatingIceFloes.IsEmpty())
	{
		for (FFloatingIceBerg& Berg : FloatingIceFloes)
		{
			if (UStaticMeshComponent* Comp = Berg.Mesh.Get())
			{
				const int32 NumMats = Comp->GetNumMaterials();
				if (NumMats > 0 && GlacierSnowMat != nullptr) Comp->SetMaterial(0, GlacierSnowMat.Get());
				if (NumMats > 1 && GlacierIceMat != nullptr) Comp->SetMaterial(1, GlacierIceMat.Get());
				if (NumMats > 2 && GlacierCliffMat != nullptr) Comp->SetMaterial(2, GlacierCliffMat.Get());
			}
		}
	}
}

void AIcebergArenaActor::BreakRopeSpan(int32 /*RopeIndex*/)
{
	// Perimeter safety ropes removed for open circular iceberg arena
}

void AIcebergArenaActor::ResetArenaObstacles()
{
	// Open circular iceberg arena has no breakable perimeter obstacles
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

void AIcebergArenaActor::SetupArcticAtmosphereAndSky()
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	// 1. Crisp afternoon Polar Sun lighting up arena snow, glacier facets & ocean sun-diamonds
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		if (ADirectionalLight* Sun = *It)
		{
			if (UDirectionalLightComponent* SunComp = Sun->FindComponentByClass<UDirectionalLightComponent>())
			{
				SunComp->SetMobility(EComponentMobility::Movable);
				SunComp->SetAtmosphereSunLight(true);
				SunComp->SetAtmosphereSunLightIndex(0);
				SunComp->SetIntensity(3.8f);
				SunComp->SetLightColor(FLinearColor(1.0f, 0.985f, 0.96f));
				SunComp->SetEnableLightShaftOcclusion(true);
				SunComp->SetEnableLightShaftBloom(true);
			}
			Sun->SetActorRotation(FRotator(-34.0f, -52.0f, 0.0f));
		}
	}

	// 2. Real Earth-density Polar Sky Atmosphere (default Earth RayleighScatteringScale = 0.0331f; 0.026f is crisp polar air!)
	for (TActorIterator<ASkyAtmosphere> It(World); It; ++It)
	{
		if (ASkyAtmosphere* Atmo = *It)
		{
			if (USkyAtmosphereComponent* AtmoComp = Atmo->FindComponentByClass<USkyAtmosphereComponent>())
			{
				AtmoComp->SetMultiScatteringFactor(1.0f);
				AtmoComp->SetRayleighScatteringScale(0.026f);
				AtmoComp->SetRayleighScattering(FLinearColor(0.175287f, 0.409607f, 1.0f));
				AtmoComp->SetMieScatteringScale(0.0028f);
				AtmoComp->SetMieAnisotropy(0.82f);
				AtmoComp->SetAerialPespectiveViewDistanceScale(1.0f);
			}
		}
	}

	// 3. Lightweight Opaque Unlit Sky + Drifting Polar Clouds Dome (~0.15ms GPU, zero raymarch lag, reflected cleanly on water!)
	UStaticMesh* ResolvedSkyMesh = SkySphereMesh.Get() ? SkySphereMesh.Get() : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/EngineSky/SM_SkySphere.SM_SkySphere"));
	UMaterialInterface* ResolvedCloudMat = CloudDomeMat.Get() ? CloudDomeMat.Get() : LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environment/Arena/Materials/M_ArcticCloudDome.M_ArcticCloudDome"));
	if (ResolvedSkyMesh != nullptr && ResolvedCloudMat != nullptr)
	{
		UStaticMeshComponent* SkyDomeComp = NewObject<UStaticMeshComponent>(this);
		SkyDomeComp->SetStaticMesh(ResolvedSkyMesh);
		SkyDomeComp->SetMaterial(0, ResolvedCloudMat);
		SkyDomeComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SkyDomeComp->SetCastShadow(false);
		SkyDomeComp->bCastDynamicShadow = false;
		SkyDomeComp->bAffectDistanceFieldLighting = false;
		SkyDomeComp->SetupAttachment(Root);
		SkyDomeComp->RegisterComponent();
		SkyDomeComp->SetWorldLocation(FVector(0.0f, 0.0f, -18000.0f));
		SkyDomeComp->SetWorldScale3D(FVector(2400.0f, 2400.0f, 2400.0f));
	}

	// 4. Clean Crystal Horizon Air (vivid azure sky + turquoise ocean clarity, subtle far horizon softness only)
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		if (AExponentialHeightFog* Fog = *It)
		{
			if (UExponentialHeightFogComponent* FogComp = Fog->FindComponentByClass<UExponentialHeightFogComponent>())
			{
				FogComp->SetFogDensity(0.00055f);
				FogComp->SetStartDistance(9500.0f);
				FogComp->SetFogHeightFalloff(0.22f);
				FogComp->SetFogMaxOpacity(0.18f);
				FogComp->SetFogInscatteringColor(FLinearColor(0.46f, 0.78f, 1.0f));
				FogComp->SetDirectionalInscatteringColor(FLinearColor(1.0f, 0.99f, 0.96f));
			}
		}
	}

	// 5. Capture Sky once cleanly (zero per-frame RealTimeCapture lag) and lift glacier ambient fill
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		if (ASkyLight* Sky = *It)
		{
			if (USkyLightComponent* SkyComp = Sky->FindComponentByClass<USkyLightComponent>())
			{
#if UE_VERSION_OLDER_THAN(5, 4, 0)
				SkyComp->SetRealTimeCaptureEnabled(false);
#else
				SkyComp->SetRealTimeCapture(false);
#endif
				SkyComp->SetIntensity(2.15f);
				SkyComp->RecaptureSky();
			}
		}
	}

	// 6. Balanced fast PostProcessVolume (normal 1.0x Lumen reflection quality + crisp exposure)
	bool bHasUnboundPPV = false;
	for (TActorIterator<APostProcessVolume> It(World); It; ++It)
	{
		if (APostProcessVolume* PPV = *It)
		{
			if (PPV->bUnbound)
			{
				PPV->Settings.bOverride_LumenReflectionQuality = true;
				PPV->Settings.LumenReflectionQuality = 0.5f;
				PPV->Settings.bOverride_LumenFinalGatherQuality = true;
				PPV->Settings.LumenFinalGatherQuality = 0.5f;
				PPV->Settings.bOverride_BloomIntensity = true;
				PPV->Settings.BloomIntensity = 0.30f;
				PPV->Settings.bOverride_BloomThreshold = true;
				PPV->Settings.BloomThreshold = 1.25f;
				PPV->Settings.bOverride_VignetteIntensity = true;
				PPV->Settings.VignetteIntensity = 0.16f;
				bHasUnboundPPV = true;
			}
		}
	}
	if (!bHasUnboundPPV)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>(FVector::ZeroVector, FRotator::ZeroRotator, Params))
		{
			PPV->bEnabled = true;
			PPV->bUnbound = true;
			PPV->Priority = 5.0f;
			PPV->Settings.bOverride_LumenReflectionQuality = true;
			PPV->Settings.LumenReflectionQuality = 0.5f;
			PPV->Settings.bOverride_LumenFinalGatherQuality = true;
			PPV->Settings.LumenFinalGatherQuality = 0.5f;
			PPV->Settings.bOverride_BloomIntensity = true;
			PPV->Settings.BloomIntensity = 0.30f;
			PPV->Settings.bOverride_BloomThreshold = true;
			PPV->Settings.BloomThreshold = 1.25f;
			PPV->Settings.bOverride_VignetteIntensity = true;
			PPV->Settings.VignetteIntensity = 0.16f;
			PPV->Settings.bOverride_AutoExposureBias = true;
			PPV->Settings.AutoExposureBias = 0.15f;
			PPV->Settings.bOverride_AutoExposureMinBrightness = true;
			PPV->Settings.AutoExposureMinBrightness = 0.70f;
			PPV->Settings.bOverride_AutoExposureMaxBrightness = true;
			PPV->Settings.AutoExposureMaxBrightness = 1.65f;
		}
	}
}

void AIcebergArenaActor::BeginPlay()
{
	Super::BeginPlay();

	RefreshImportedAssets();
	SetupArcticAtmosphereAndSky();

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
		UMaterialInterface* Mat0 = GlacierSnowMat != nullptr ? GlacierSnowMat.Get() : SnowMat.Get();
		UMaterialInterface* Mat1 = GlacierIceMat != nullptr ? GlacierIceMat.Get() : IceRingMat.Get();
		UMaterialInterface* Mat2 = GlacierCliffMat != nullptr ? GlacierCliffMat.Get() : IceCliffMat.Get();
		const int32 NumMats = Comp->GetNumMaterials();
		if (NumMats > 0 && Mat0 != nullptr) Comp->SetMaterial(0, Mat0);
		if (NumMats > 1 && Mat1 != nullptr) Comp->SetMaterial(1, Mat1);
		if (NumMats > 2 && Mat2 != nullptr) Comp->SetMaterial(2, Mat2);
	}
	else if (GlacierSnowMat != nullptr || SnowMat != nullptr)
	{
		Comp->SetMaterial(0, GlacierSnowMat != nullptr ? GlacierSnowMat.Get() : SnowMat.Get());
	}

	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetCastShadow(false);
	Comp->bCastDynamicShadow = false;
	Comp->bAffectDistanceFieldLighting = false;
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
	Berg.MassFactor = FMath::Clamp(MassFactor, 0.0f, 1.0f);
	Berg.YawDriftAmp = FMath::Lerp(2.8f, 0.6f, Berg.MassFactor);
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

UStaticMeshComponent* AIcebergArenaActor::AcquireMistComponent(int32& OutPoolIndex, UMaterialInstanceDynamic*& OutDynMat)
{
	OutPoolIndex = INDEX_NONE;
	OutDynMat = nullptr;
	if (PlaneSplashMesh == nullptr || SnowMistMat == nullptr)
	{
		return nullptr;
	}

	for (int32 i = 0; i < MistPool.Num(); ++i)
	{
		FPooledMist& Slot = MistPool[i];
		if (!Slot.bInUse && IsValid(Slot.Mesh.Get()) && IsValid(Slot.DynMat.Get()))
		{
			Slot.bInUse = true;
			Slot.Mesh->SetVisibility(true);
			OutPoolIndex = i;
			OutDynMat = Slot.DynMat.Get();
			return Slot.Mesh.Get();
		}
	}

	if (MistPool.Num() >= 40)
	{
		return nullptr;
	}

	UStaticMeshComponent* MistComp = NewObject<UStaticMeshComponent>(this);
	MistComp->SetStaticMesh(PlaneSplashMesh.Get());
	UMaterialInstanceDynamic* DynMat = UMaterialInstanceDynamic::Create(SnowMistMat.Get(), MistComp);
	if (DynMat != nullptr)
	{
		MistComp->SetMaterial(0, DynMat);
	}
	MistComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MistComp->SetCastShadow(false);
	MistComp->bCastDynamicShadow = false;
	MistComp->bAffectDistanceFieldLighting = false;
	MistComp->SetupAttachment(Root);
	MistComp->RegisterComponent();

	FPooledMist NewSlot;
	NewSlot.Mesh = MistComp;
	NewSlot.DynMat = DynMat;
	NewSlot.bInUse = true;
	OutPoolIndex = MistPool.Add(NewSlot);
	OutDynMat = DynMat;
	return MistComp;
}

UStaticMeshComponent* AIcebergArenaActor::AcquireSolidVfxComponent(UStaticMesh* MeshAsset, UMaterialInterface* Mat, int32& OutPoolIndex)
{
	OutPoolIndex = INDEX_NONE;
	if (MeshAsset == nullptr)
	{
		return nullptr;
	}

	for (int32 i = 0; i < SolidVfxPool.Num(); ++i)
	{
		FPooledSolidVfx& Slot = SolidVfxPool[i];
		if (!Slot.bInUse && IsValid(Slot.Mesh.Get()))
		{
			UStaticMeshComponent* Comp = Slot.Mesh.Get();
			if (Comp->GetStaticMesh() != MeshAsset)
			{
				Comp->SetStaticMesh(MeshAsset);
			}
			if (Mat != nullptr && Comp->GetMaterial(0) != Mat)
			{
				Comp->SetMaterial(0, Mat);
			}
			Comp->SetVisibility(true);
			Slot.bInUse = true;
			OutPoolIndex = i;
			return Comp;
		}
	}

	if (SolidVfxPool.Num() >= 64)
	{
		return nullptr;
	}

	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
	Comp->SetStaticMesh(MeshAsset);
	if (Mat != nullptr)
	{
		Comp->SetMaterial(0, Mat);
	}
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetCastShadow(false);
	Comp->bCastDynamicShadow = false;
	Comp->bAffectDistanceFieldLighting = false;
	Comp->SetupAttachment(Root);
	Comp->RegisterComponent();

	FPooledSolidVfx NewSlot;
	NewSlot.Mesh = Comp;
	NewSlot.bInUse = true;
	OutPoolIndex = SolidVfxPool.Add(NewSlot);
	return Comp;
}

void AIcebergArenaActor::ReleaseSplashParticle(FSplashParticle& Particle)
{
	if (Particle.bIsSnowMist)
	{
		if (Particle.PoolIndex >= 0 && Particle.PoolIndex < MistPool.Num())
		{
			MistPool[Particle.PoolIndex].bInUse = false;
			if (IsValid(MistPool[Particle.PoolIndex].Mesh.Get()))
			{
				MistPool[Particle.PoolIndex].Mesh->SetVisibility(false);
			}
			Particle.PoolIndex = INDEX_NONE;
			return;
		}
	}
	else if (Particle.PoolIndex >= 0 && Particle.PoolIndex < SolidVfxPool.Num())
	{
		SolidVfxPool[Particle.PoolIndex].bInUse = false;
		if (IsValid(SolidVfxPool[Particle.PoolIndex].Mesh.Get()))
		{
			SolidVfxPool[Particle.PoolIndex].Mesh->SetVisibility(false);
		}
		Particle.PoolIndex = INDEX_NONE;
		return;
	}

	if (Particle.Mesh != nullptr)
	{
		Particle.Mesh->DestroyComponent();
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
			int32 PoolIdx = INDEX_NONE;
			UMaterialInterface* RingMat = (r == 0) ? SplashMatWhite.Get() : SplashMatFoam.Get();
			UStaticMeshComponent* RingComp = AcquireSolidVfxComponent(CylinderSplashMesh.Get(), RingMat, PoolIdx);
			if (RingComp == nullptr)
			{
				continue;
			}
			RingComp->SetWorldLocationAndRotation(Origin + FVector(0.0f, 0.0f, 2.5f - static_cast<float>(r) * 1.2f), FRotator::ZeroRotator);
			const float InitSc = (r == 0) ? 0.55f : 0.85f;
			RingComp->SetWorldScale3D(FVector(InitSc, InitSc, 0.05f));

			FSplashParticle RingP;
			RingP.Mesh = RingComp;
			RingP.PoolIndex = PoolIdx;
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
		int32 PoolIdx = INDEX_NONE;
		UMaterialInterface* DropMat = (i % 3 == 0 && SplashMatFoam != nullptr) ? SplashMatFoam.Get() : SplashMatWhite.Get();
		UStaticMeshComponent* Drop = AcquireSolidVfxComponent(SphereSplashMesh.Get(), DropMat, PoolIdx);
		if (Drop == nullptr)
		{
			break;
		}
		Drop->SetWorldLocationAndRotation(Origin, FRotator::ZeroRotator);

		const float Ang = (2.0f * PI * static_cast<float>(i) / static_cast<float>(NumDrops)) + 0.13f * static_cast<float>(i % 5);
		const float OutSpeed = 115.0f + 48.0f * static_cast<float>(i % 5);
		const float UpSpeed = 320.0f + 78.0f * static_cast<float>(i % 4);
		const float Scale = 0.16f + 0.075f * static_cast<float>(i % 4);
		Drop->SetWorldScale3D(FVector(Scale));

		FSplashParticle P;
		P.Mesh = Drop;
		P.PoolIndex = PoolIdx;
		P.Velocity = FVector(FMath::Cos(Ang) * OutSpeed, FMath::Sin(Ang) * OutSpeed, UpSpeed);
		P.ElapsedSec = 0.0f;
		P.DurationSec = 0.80f + 0.12f * static_cast<float>(i % 4);
		P.BaseScale = Scale;
		P.GravityZ = 1150.0f;
		P.bIsFoamRing = false;
		ActiveSplashes.Add(P);
	}
}

void AIcebergArenaActor::SpawnSnowPuff(const FVector& GroundLocation, const FVector& MoveVelocity, float Scale)
{
	if (GetWorld() == nullptr || ActiveSplashes.Num() > 96)
	{
		return;
	}

	const FVector MoveDir2D = FVector(MoveVelocity.X, MoveVelocity.Y, 0.0f).GetSafeNormal();
	const FVector BackDir = MoveDir2D.IsNearlyZero() ? FVector(-1.0f, 0.0f, 0.0f) : -MoveDir2D;
	const FVector RightDir = FVector(-BackDir.Y, BackDir.X, 0.0f);
	const float MoveYawDeg = BackDir.Rotation().Yaw;

	// 1. Pooled expanding snow-powder wisps
	if (PlaneSplashMesh != nullptr && SnowMistMat != nullptr)
	{
		for (int32 i = 0; i < 2; ++i)
		{
			int32 PoolIdx = INDEX_NONE;
			UMaterialInstanceDynamic* DynMat = nullptr;
			UStaticMeshComponent* MistComp = AcquireMistComponent(PoolIdx, DynMat);
			if (MistComp == nullptr)
			{
				break;
			}
			const float InitOpacity = FMath::Clamp(0.40f + Scale * 0.70f, 0.35f, 0.72f);
			if (DynMat != nullptr)
			{
				DynMat->SetScalarParameterValue(TEXT("OpacityFade"), InitOpacity);
			}

			const float SideJitter = (i == 0 ? -1.0f : 1.0f) * FMath::FRandRange(4.0f, 14.0f);
			const FVector SpawnPos = GroundLocation + RightDir * SideJitter + BackDir * FMath::FRandRange(2.0f, 10.0f) + FVector(0.0f, 0.0f, 4.0f + i * 5.0f);
			const float PitchTilt = (i == 0) ? FMath::FRandRange(12.0f, 24.0f) : FMath::FRandRange(52.0f, 70.0f);
			MistComp->SetWorldLocationAndRotation(SpawnPos, FRotator(PitchTilt, MoveYawDeg + FMath::FRandRange(-35.0f, 35.0f), FMath::FRandRange(-20.0f, 20.0f)));

			const float BaseMistScale = FMath::Clamp(Scale * 1.15f, 0.16f, 0.44f);
			MistComp->SetWorldScale3D(FVector(BaseMistScale));

			FSplashParticle P;
			P.Mesh = MistComp;
			P.DynMat = DynMat;
			P.PoolIndex = PoolIdx;
			P.Velocity = BackDir * FMath::FRandRange(40.0f, 95.0f) + RightDir * (SideJitter * 3.2f) + FVector(0.0f, 0.0f, FMath::FRandRange(22.0f, 48.0f));
			P.SpinRate = FRotator(0.0f, (i == 0 ? 1.0f : -1.0f) * FMath::FRandRange(35.0f, 75.0f), 0.0f);
			P.ElapsedSec = 0.0f;
			P.DurationSec = FMath::FRandRange(0.40f, 0.55f);
			P.BaseScale = BaseMistScale;
			P.BaseOpacity = InitOpacity;
			P.GravityZ = 40.0f;
			P.bIsSnowMist = true;
			ActiveSplashes.Add(P);
		}
	}

	// 2. Pooled tumbling ice-crystal micro-chips (only on brisk run/sprint/carve steps)
	if (ConeSplashMesh != nullptr && SplashMatFoam != nullptr && Scale >= 0.19f)
	{
		const int32 ShardCount = (Scale >= 0.28f) ? 3 : 2;
		for (int32 i = 0; i < ShardCount; ++i)
		{
			int32 PoolIdx = INDEX_NONE;
			UMaterialInterface* Mat = (i % 2 == 0) ? SplashMatFoam.Get() : SplashMatWhite.Get();
			UStaticMeshComponent* Shard = AcquireSolidVfxComponent(ConeSplashMesh.Get(), Mat, PoolIdx);
			if (Shard == nullptr)
			{
				break;
			}

			const float Lat = FMath::FRandRange(-16.0f, 16.0f);
			Shard->SetWorldLocationAndRotation(
				GroundLocation + RightDir * Lat + FVector(0.0f, 0.0f, 5.0f),
				FRotator(FMath::FRandRange(-75.0f, 75.0f), FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(-75.0f, 75.0f)));

			const FVector CrystalDims(0.022f, 0.022f, FMath::FRandRange(0.055f, 0.088f));
			Shard->SetWorldScale3D(CrystalDims);

			FSplashParticle P;
			P.Mesh = Shard;
			P.PoolIndex = PoolIdx;
			P.NonUniformScale = CrystalDims;
			P.BaseScale = 1.0f;
			P.Velocity = BackDir * FMath::FRandRange(80.0f, 165.0f) + RightDir * FMath::FRandRange(-55.0f, 55.0f) + FVector(0.0f, 0.0f, FMath::FRandRange(115.0f, 205.0f));
			P.SpinRate = FRotator(FMath::FRandRange(-540.0f, 540.0f), FMath::FRandRange(-480.0f, 480.0f), FMath::FRandRange(-540.0f, 540.0f));
			P.ElapsedSec = 0.0f;
			P.DurationSec = FMath::FRandRange(0.28f, 0.42f);
			P.GravityZ = 980.0f;
			ActiveSplashes.Add(P);
		}
	}
}

void AIcebergArenaActor::SpawnImpactBurst(const FVector& HitLocation, bool bBlockedOrHeavy)
{
	if (GetWorld() == nullptr || ActiveSplashes.Num() > 96)
	{
		return;
	}

	// Pooled frost mist puffs at impact point
	if (PlaneSplashMesh != nullptr && SnowMistMat != nullptr)
	{
		for (int32 i = 0; i < 2; ++i)
		{
			int32 PoolIdx = INDEX_NONE;
			UMaterialInstanceDynamic* DynMat = nullptr;
			UStaticMeshComponent* MistComp = AcquireMistComponent(PoolIdx, DynMat);
			if (MistComp == nullptr)
			{
				break;
			}
			const float InitOpacity = bBlockedOrHeavy ? 0.45f : 0.32f;
			if (DynMat != nullptr)
			{
				DynMat->SetScalarParameterValue(TEXT("OpacityFade"), InitOpacity);
			}

			const FVector Jitter(FMath::FRandRange(-10.0f, 10.0f), FMath::FRandRange(-10.0f, 10.0f), FMath::FRandRange(-4.0f, 12.0f));
			MistComp->SetWorldLocationAndRotation(
				HitLocation + Jitter,
				FRotator(FMath::FRandRange(35.0f, 75.0f), FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(-20.0f, 20.0f)));
			const float BaseMistScale = bBlockedOrHeavy ? 0.24f : 0.17f;
			MistComp->SetWorldScale3D(FVector(BaseMistScale));

			FSplashParticle P;
			P.Mesh = MistComp;
			P.DynMat = DynMat;
			P.PoolIndex = PoolIdx;
			P.Velocity = FVector(FMath::FRandRange(-75.0f, 75.0f), FMath::FRandRange(-75.0f, 75.0f), FMath::FRandRange(30.0f, 80.0f));
			P.SpinRate = FRotator(0.0f, FMath::FRandRange(-90.0f, 90.0f), 0.0f);
			P.ElapsedSec = 0.0f;
			P.DurationSec = bBlockedOrHeavy ? 0.34f : 0.25f;
			P.BaseScale = BaseMistScale;
			P.BaseOpacity = InitOpacity;
			P.GravityZ = 50.0f;
			P.bIsSnowMist = true;
			ActiveSplashes.Add(P);
		}
	}

	// Pooled airborne ice-crystal shards
	UStaticMesh* ShardMesh = (ConeSplashMesh != nullptr) ? ConeSplashMesh.Get() : SphereSplashMesh.Get();
	if (ShardMesh == nullptr)
	{
		return;
	}
	const int32 ShardCount = bBlockedOrHeavy ? 8 : 5;
	for (int32 i = 0; i < ShardCount; ++i)
	{
		int32 PoolIdx = INDEX_NONE;
		UMaterialInterface* Mat = ((i % 2 == 0) && SplashMatFoam != nullptr) ? SplashMatFoam.Get() : SplashMatWhite.Get();
		UStaticMeshComponent* Shard = AcquireSolidVfxComponent(ShardMesh, Mat, PoolIdx);
		if (Shard == nullptr)
		{
			break;
		}
		Shard->SetWorldLocationAndRotation(
			HitLocation,
			FRotator(FMath::FRandRange(-70.0f, 70.0f), FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(-70.0f, 70.0f)));

		const float Ang = 2.0f * PI * static_cast<float>(i) / static_cast<float>(ShardCount);
		const float OutSpeed = bBlockedOrHeavy ? (250.0f + 45.0f * (i % 3)) : (180.0f + 35.0f * (i % 3));
		const float UpSpeed = 140.0f + 55.0f * (i % 3);
		const float Sc = 0.045f + 0.012f * (i % 3);
		const FVector CrystalScale(Sc, Sc, Sc * 1.55f);
		Shard->SetWorldScale3D(CrystalScale);

		FSplashParticle P;
		P.Mesh = Shard;
		P.PoolIndex = PoolIdx;
		P.NonUniformScale = CrystalScale;
		P.BaseScale = 1.0f;
		P.SpinRate = FRotator(FMath::FRandRange(-540.0f, 540.0f), FMath::FRandRange(-480.0f, 480.0f), FMath::FRandRange(-540.0f, 540.0f));
		P.Velocity = FVector(FMath::Cos(Ang) * OutSpeed, FMath::Sin(Ang) * OutSpeed, UpSpeed);
		P.ElapsedSec = 0.0f;
		P.DurationSec = bBlockedOrHeavy ? 0.34f : 0.25f;
		P.GravityZ = 1100.0f;
		P.bIsFoamRing = false;
		ActiveSplashes.Add(P);
	}
}

static void EvaluateOceanWaveAt(float WorldX, float WorldY, float TimeSec, float& OutDz, float& OutSlopeX, float& OutSlopeY)
{
	constexpr float TwoPi = 2.0f * PI;
	const float WarpPx = (WorldY * 0.000085f + TimeSec * 0.028f) * TwoPi;
	const float WarpPy = (WorldX * 0.000078f - TimeSec * 0.022f) * TwoPi;
	const float Wx = WorldX + FMath::Sin(WarpPx) * 140.0f;
	const float Wy = WorldY + FMath::Cos(WarpPy) * 140.0f;

	struct FPrecomputedWave
	{
		float Dx;
		float Dy;
		float InvWl;
		float Amp;
		float SpeedCps;
		float Phase0;
		float SlopeGain;
	};
	auto MakeWave = [](float AngDeg, float Wl, float Amp, float SpeedCps, float Phase0) -> FPrecomputedWave
	{
		const float Rad = FMath::DegreesToRadians(AngDeg);
		return { FMath::Cos(Rad), FMath::Sin(Rad), 1.0f / Wl, Amp, SpeedCps, Phase0, (2.0f * PI * Amp) / Wl };
	};
	static const FPrecomputedWave Waves[6] = {
		MakeWave( 22.0f,  640.0f,  7.5f, 0.34f, 0.11f),
		MakeWave( 79.0f, 1120.0f, 13.5f, 0.26f, 0.37f),
		MakeWave(141.0f, 1780.0f, 19.5f, 0.20f, 0.63f),
		MakeWave(207.0f, 2680.0f, 25.0f, 0.15f, 0.24f),
		MakeWave(274.0f, 4100.0f, 27.5f, 0.11f, 0.81f),
		MakeWave(331.0f, 6200.0f, 21.0f, 0.08f, 0.49f),
	};

	OutDz = 0.0f;
	OutSlopeX = 0.0f;
	OutSlopeY = 0.0f;
	for (const FPrecomputedWave& W : Waves)
	{
		const float Phase = ((Wx * W.Dx + Wy * W.Dy) * W.InvWl - W.SpeedCps * TimeSec + W.Phase0) * TwoPi;
		const float S = FMath::Sin(Phase);
		const float C = FMath::Cos(Phase);
		OutDz += W.Amp * S;
		const float SlopeMag = W.SlopeGain * C;
		OutSlopeX += SlopeMag * W.Dx;
		OutSlopeY += SlopeMag * W.Dy;
	}
}

void AIcebergArenaActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	ElapsedAnimSec += DeltaTime;
	const float WaveTimeSec = GetWorld() ? GetWorld()->GetTimeSeconds() : ElapsedAnimSec;

	// 1. Subtle warm firelight flicker on the 6 perimeter torches (throttled to 20 Hz)
	TorchAnimAccum += DeltaTime;
	if (TorchAnimAccum >= 0.05f)
	{
		TorchAnimAccum = 0.0f;
		for (int32 i = 0; i < TorchLights.Num(); ++i)
		{
			if (UPointLightComponent* Light = TorchLights[i].Get())
			{
				const float Phase = ElapsedAnimSec * 7.5f + static_cast<float>(i) * 1.7f;
				const float Wave = 0.5f * FMath::Sin(Phase) + 0.35f * FMath::Sin(Phase * 2.3f + 0.8f);
				Light->SetIntensity(3500.0f + Wave * 650.0f);
			}
		}
	}

	// 2. Wave-synchronized buoyant heave and tilt on every floating Antarctic berg & floe (30 Hz)
	BergAnimAccum += DeltaTime;
	if (BergAnimAccum >= (1.0f / 30.0f))
	{
		BergAnimAccum = 0.0f;
		for (const FFloatingIceBerg& Berg : FloatingIceFloes)
		{
			if (UStaticMeshComponent* Comp = Berg.Mesh.Get())
			{
				float WaveDz = 0.0f;
				float SlopeX = 0.0f;
				float SlopeY = 0.0f;
				EvaluateOceanWaveAt(Berg.BaseLocation.X, Berg.BaseLocation.Y, WaveTimeSec, WaveDz, SlopeX, SlopeY);

				const float BuoyancyGain = FMath::Lerp(0.95f, 0.50f, Berg.MassFactor);
				const float TiltGain = FMath::Lerp(1.65f, 0.52f, Berg.MassFactor);
				const float YawOff = FMath::Sin(WaveTimeSec * 0.55f + Berg.BaseLocation.X * 0.002f) * Berg.YawDriftAmp;

				const FVector TiltedUp(-SlopeX * TiltGain, -SlopeY * TiltGain, 1.0f);
				const FQuat WaveTiltQuat = FQuat::FindBetweenNormals(FVector::UpVector, TiltedUp.GetSafeNormal());
				const FQuat YawQuat = FRotator(0.0f, Berg.BaseYawDeg + YawOff, 0.0f).Quaternion();

				Comp->SetRelativeLocationAndRotation(
					Berg.BaseLocation + FVector(0.0f, 0.0f, WaveDz * BuoyancyGain),
					(WaveTiltQuat * YawQuat).Rotator());
			}
		}
	}

	// 3. Animate & release pooled water splash / mist / crystal components
	for (int32 i = ActiveSplashes.Num() - 1; i >= 0; --i)
	{
		FSplashParticle& P = ActiveSplashes[i];
		P.ElapsedSec += DeltaTime;
		const float Alpha = FMath::Clamp(P.ElapsedSec / P.DurationSec, 0.0f, 1.0f);

		if (P.Mesh == nullptr || Alpha >= 1.0f)
		{
			ReleaseSplashParticle(P);
			ActiveSplashes.RemoveAtSwap(i);
			continue;
		}

		if (P.bIsFoamRing)
		{
			const float RadiusScale = P.BaseScale + Alpha * P.RingExpandRate;
			const float ThickScale = FMath::Lerp(0.06f, 0.004f, Alpha);
			P.Mesh->SetWorldScale3D(FVector(RadiusScale, RadiusScale, ThickScale));
		}
		else if (P.bIsSnowMist)
		{
			P.Velocity.Z -= P.GravityZ * DeltaTime;
			P.Velocity *= FMath::Max(0.0f, 1.0f - DeltaTime * 3.2f);
			P.Mesh->SetWorldLocation(P.Mesh->GetComponentLocation() + P.Velocity * DeltaTime);
			if (!P.SpinRate.IsNearlyZero())
			{
				P.Mesh->AddWorldRotation(P.SpinRate * DeltaTime);
			}
			const float ExpandScale = P.BaseScale * (1.0f + Alpha * 1.55f);
			P.Mesh->SetWorldScale3D(FVector(ExpandScale));
			if (P.DynMat != nullptr)
			{
				const float FadeOut = FMath::Square(1.0f - Alpha);
				P.DynMat->SetScalarParameterValue(TEXT("OpacityFade"), P.BaseOpacity * FadeOut);
			}
		}
		else
		{
			P.Velocity.Z -= P.GravityZ * DeltaTime;
			const FVector NewLoc = P.Mesh->GetComponentLocation() + P.Velocity * DeltaTime;
			P.Mesh->SetWorldLocation(NewLoc);
			if (!P.SpinRate.IsNearlyZero())
			{
				P.Mesh->AddWorldRotation(P.SpinRate * DeltaTime);
			}
			const float CurScale = P.BaseScale * (1.0f - Alpha * 0.85f);
			P.Mesh->SetWorldScale3D(P.NonUniformScale * FMath::Max(0.02f, CurScale));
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
