#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PulseImpactEffect.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UCLASS()
class APulseImpactEffect : public AActor
{
	GENERATED_BODY()

public:
	APulseImpactEffect();
	virtual void Tick(float DeltaSeconds) override;

	static void SpawnHit(UWorld& World, const FHitResult& Hit);
	static void SpawnDestruction(UWorld& World, const FVector& Location, float Scale = 1.0f);

private:
	void Start(const FVector& Normal, bool bDestruction, float Scale);
	void UpdateVisuals();

	struct FSpark
	{
		FVector Velocity;
		float Width;
		float Length;
	};

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Streaks;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Flash;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SparkMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> FlashMaterial;

	TArray<FSpark> Sparks;
	TArray<FTransform> SparkTransforms;
	float Age = 0.0f;
	float Duration = 0.19f;
	float FlashSize = 0.0f;
	float FallAcceleration = 0.0f;
};
