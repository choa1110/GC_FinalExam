#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PulseDrone.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class USoundBase;
class USphereComponent;
class UStaticMeshComponent;

UCLASS()
class APulseDrone : public AActor
{
	GENERATED_BODY()

public:
	APulseDrone();
	void Configure(int32 InNumber, float InPatrolWidth, bool bInArmed);
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;
	FVector GetHudAnchor() const;
	float GetHealthFraction() const { return Health / MaxHealth; }
	bool IsCharging() const { return bCharging; }
	bool IsActive() const { return Health > 0.0f; }
	int32 GetNumber() const { return Number; }

protected:
	virtual void BeginPlay() override;

private:
	void Fire(const FVector& Direction);
	void UpdateCore(float Strength, const FLinearColor& Tint);
	void DisableDrone();

	UPROPERTY()
	TObjectPtr<USphereComponent> Collision;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Shell;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Core;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Details;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> CoreLight;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CoreMaterial;
	UPROPERTY()
	TObjectPtr<USoundBase> ChargeSound;
	UPROPERTY()
	TObjectPtr<USoundBase> DisableSound;

	FVector Origin = FVector::ZeroVector;
	FVector LockedTarget = FVector::ZeroVector;
	float Age = 0.0f;
	float NextPulse = 0.0f;
	float ChargeTime = 0.0f;
	float PatrolWidth = 0.0f;
	float Health = 90.0f;
	float MaxHealth = 90.0f;
	float HitFlash = 0.0f;
	int32 Number = 0;
	bool bArmed = false;
	bool bCharging = false;
};

UCLASS()
class APulseBolt : public AActor
{
	GENERATED_BODY()

public:
	APulseBolt();
	void Launch(const FVector& Direction, float Speed = 1180.0f, float Damage = 16.0f,
		FLinearColor Tint = FLinearColor(1.0f, 0.11f, 0.035f));
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY()
	TObjectPtr<USceneComponent> Visual;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> HotCore;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Trail;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Wake;
	FVector Velocity = FVector::ZeroVector;
	float HitDamage = 16.0f;
};
