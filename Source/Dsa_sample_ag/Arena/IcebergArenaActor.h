#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IcebergArenaActor.generated.h"

class UStaticMeshComponent;

/**
 * Static circular snowy iceberg arena imported from Blender,
 * surrounded by deep seawater and 5 perimeter spawn transforms.
 */
UCLASS()
class DSA_SAMPLE_AG_API AIcebergArenaActor : public AActor
{
	GENERATED_BODY()

public:
	AIcebergArenaActor();

	UFUNCTION(BlueprintCallable, Category = "IceBrawler|Arena")
	FTransform GetSpawnTransform(int32 SpawnIndex) const;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TObjectPtr<UStaticMeshComponent> ArenaMesh;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TObjectPtr<UStaticMeshComponent> SeawaterMesh;
};
