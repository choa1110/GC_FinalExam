#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PulseRelay.generated.h"

class UMaterialInstanceDynamic;
class UAnimSequence;
class UCapsuleComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class USoundBase;

UCLASS()
class APulseRelay : public AActor
{
	GENERATED_BODY()

public:
	APulseRelay();
	void SetSubjectAppearance(int32 Index);
	void SetShielded(bool bShielded);
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<UCapsuleComponent> Target;
	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Subject;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> StatusLight;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Restraints;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CellMaterial;
	UPROPERTY()
	TObjectPtr<UAnimSequence> Idle;
	UPROPERTY()
	TObjectPtr<UAnimSequence> Attack;
	UPROPERTY()
	TObjectPtr<UAnimSequence> Shutdown;
	UPROPERTY()
	TObjectPtr<USoundBase> ChargeSound;
	FVector LockedPosition = FVector::ZeroVector;
	float AttackAt = 0.0f;
	float NextCharge = 0.0f;
	float Health = 125.0f;
	int32 ShotsLeft = 0;
	bool bGuardShield = false;
};
