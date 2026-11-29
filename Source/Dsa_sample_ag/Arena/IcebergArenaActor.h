#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IcebergArenaActor.generated.h"

class UMaterial;
class UMaterialExpression;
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
class DSA_SAMPLE_AG_API AIcebergArenaActor : public AActor
{
	GENERATED_BODY()

public:
	AIcebergArenaActor();

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Arena")
	FTransform GetSpawnTransform(int32 SpawnIndex) const;

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Arena")
	void SpawnWaterSplash(const FVector& WaterLocation);

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Editor")
	static bool ConnectMaterialWorldPositionOffset(UMaterial* Material, UMaterialExpression* Expression);

	UFUNCTION(BlueprintPure, Category = "IceBrawler|Editor")
	static bool HasMaterialWorldPositionOffset(UMaterial* Material);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

private:
	void RefreshImportedAssets();
	struct FFloatingIceBerg
	{
		TObjectPtr<UStaticMeshComponent> Mesh = nullptr;
		FVector BaseLocation = FVector::ZeroVector;
		float BaseYawDeg = 0.0f;
		float BobPhaseA = 0.0f;
		float BobPhaseB = 0.0f;
		float BobAmplitude = 8.0f;
		float TiltAmplitude = 1.8f;
		float WaveSpeedScale = 1.0f;
		float YawDriftAmp = 1.2f;
	};

	struct FSplashParticle
	{
		TObjectPtr<UStaticMeshComponent> Mesh = nullptr;
		FVector Velocity = FVector::ZeroVector;
		float ElapsedSec = 0.0f;
		float DurationSec = 1.0f;
		float BaseScale = 0.25f;
		float RingExpandRate = 2.8f;
		bool bIsFoamRing = false;
	};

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

	UPROPERTY()
	TObjectPtr<UStaticMesh> SphereSplashMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderSplashMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> BergSpireMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> BergTabularMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> BergRidgeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FloeMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SnowMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> IceRingMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> IceCliffMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SplashMatWhite;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SplashMatFoam;

	TArray<FFloatingIceBerg> FloatingIceFloes;
	TArray<FSplashParticle> ActiveSplashes;
	float ElapsedAnimSec = 0.0f;
};
