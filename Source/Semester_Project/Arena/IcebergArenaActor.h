#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IcebergArenaActor.generated.h"

class UMaterial;
class UMaterialExpression;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Circular snowy iceberg arena imported from Blender,
 * surrounded by a living Antarctic ocean, sculpted floating icebergs and floes,
 * flickering perimeter torches, and dynamic splash bursts.
 */
UCLASS()
class SEMESTER_PROJECT_API AIcebergArenaActor : public AActor
{
	GENERATED_BODY()

public:
	AIcebergArenaActor();

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Arena")
	FTransform GetSpawnTransform(int32 SpawnIndex) const;

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Arena")
	void SpawnWaterSplash(const FVector& WaterLocation);

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Arena")
	void SpawnSnowPuff(const FVector& GroundLocation, const FVector& MoveVelocity, float Scale = 0.22f);

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Arena")
	void SpawnImpactBurst(const FVector& HitLocation, bool bBlockedOrHeavy);

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Arena")
	void BreakRopeSpan(int32 RopeIndex);

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Arena")
	void ResetArenaObstacles();

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Editor")
	static bool ConnectMaterialWorldPositionOffset(UMaterial* Material, UMaterialExpression* Expression);

	UFUNCTION(BlueprintPure, Category = "IceBrawler|Editor")
	static bool HasMaterialWorldPositionOffset(UMaterial* Material);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

private:
	void RefreshImportedAssets();
	void SetupArcticAtmosphereAndSky();
	struct FFloatingIceBerg
	{
		TObjectPtr<UStaticMeshComponent> Mesh = nullptr;
		FVector BaseLocation = FVector::ZeroVector;
		float BaseYawDeg = 0.0f;
		float MassFactor = 0.5f;
		float YawDriftAmp = 1.2f;
	};

	struct FSplashParticle
	{
		TObjectPtr<UStaticMeshComponent> Mesh = nullptr;
		TObjectPtr<UMaterialInstanceDynamic> DynMat = nullptr;
		FVector Velocity = FVector::ZeroVector;
		FVector NonUniformScale = FVector(1.0f);
		FRotator SpinRate = FRotator::ZeroRotator;
		float ElapsedSec = 0.0f;
		float DurationSec = 1.0f;
		float BaseScale = 0.25f;
		float BaseOpacity = 0.55f;
		float RingExpandRate = 2.8f;
		float GravityZ = 1150.0f;
		int32 PoolIndex = INDEX_NONE;
		bool bIsFoamRing = false;
		bool bIsSnowMist = false;
	};

	struct FPooledMist
	{
		TObjectPtr<UStaticMeshComponent> Mesh = nullptr;
		TObjectPtr<UMaterialInstanceDynamic> DynMat = nullptr;
		bool bInUse = false;
	};

	struct FPooledSolidVfx
	{
		TObjectPtr<UStaticMeshComponent> Mesh = nullptr;
		bool bInUse = false;
	};

	UStaticMeshComponent* AcquireMistComponent(int32& OutPoolIndex, UMaterialInstanceDynamic*& OutDynMat);
	UStaticMeshComponent* AcquireSolidVfxComponent(UStaticMesh* MeshAsset, UMaterialInterface* Mat, int32& OutPoolIndex);
	void ReleaseSplashParticle(FSplashParticle& Particle);

	void BuildOuterIceFloes();
	void SpawnBergPlacement(UStaticMesh* MeshAsset, float AngleRad, float Dist, float YawDeg, float ScaleXY, float ScaleZ, float MassFactor, bool bCastShadow, bool bIsFallback);

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TObjectPtr<UStaticMeshComponent> ArenaMesh;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TObjectPtr<UStaticMeshComponent> SeawaterMesh;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UPointLightComponent>> TorchLights;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> RopeSpanMeshes;

	UPROPERTY()
	TObjectPtr<UStaticMesh> SphereSplashMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderSplashMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> PlaneSplashMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> ConeSplashMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> BergSpireMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> BergTabularMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> BergRidgeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FloeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> SkySphereMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> CloudDomeMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SnowMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> IceRingMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> IceCliffMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> GlacierSnowMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> GlacierIceMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> GlacierCliffMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SplashMatWhite;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SplashMatFoam;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SnowMistMat;

	TArray<FFloatingIceBerg> FloatingIceFloes;
	TArray<FSplashParticle> ActiveSplashes;
	TArray<FPooledMist> MistPool;
	TArray<FPooledSolidVfx> SolidVfxPool;
	float ElapsedAnimSec = 0.0f;
	float TorchAnimAccum = 0.0f;
	float BergAnimAccum = 0.0f;
};
