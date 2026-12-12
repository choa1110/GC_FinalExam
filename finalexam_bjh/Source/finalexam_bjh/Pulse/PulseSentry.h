#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PulseSentry.generated.h"

class APulseRelay;
class UAnimSequence;
class UCapsuleComponent;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class USoundBase;

UCLASS()
class APulseSentry : public AActor
{
	GENERATED_BODY()

public:
	APulseSentry();
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;
	void Guard(APulseRelay* Relay, bool bInBlade);
	void JoinBossEncounter();
	bool IsAlive() const { return Health > 0.0f; }
	bool IsBlade() const { return bBlade; }
	bool IsWarning() const { return Action == EAction::Windup; }
	float GetHealthFraction() const { return Health / MaxHealth; }

protected:
	virtual void BeginPlay() override;

private:
	enum class EAction : uint8 { Moving, Windup, Strike, Recover };
	void SetAction(EAction NewAction, float Duration);
	void MoveToward(const FVector& Goal, float Speed, float DeltaSeconds);
	void FireBolt();

	UPROPERTY()
	TObjectPtr<UCapsuleComponent> Target;
	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Model;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Beacon;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Weapon;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BeaconMaterial;
	UPROPERTY()
	TObjectPtr<UAnimSequence> PatrolAnimation;
	UPROPERTY()
	TObjectPtr<UAnimSequence> AimAnimation;
	UPROPERTY()
	TObjectPtr<UAnimSequence> StrikeAnimation;
	UPROPERTY()
	TObjectPtr<UAnimSequence> IdleAnimation;
	UPROPERTY()
	TObjectPtr<UAnimSequence> DeathAnimation;
	UPROPERTY()
	TObjectPtr<USoundBase> ChargeSound;
	UPROPERTY()
	TObjectPtr<USoundBase> DisableSound;
	TWeakObjectPtr<APulseRelay> ProtectedRelay;
	FVector Origin;
	FVector LockedTarget;
	FVector LungeDirection;
	EAction Action = EAction::Moving;
	float MaxHealth = 166.0f;
	float Health = 166.0f;
	float Age = 0.0f;
	float ActionTime = 0.0f;
	float Cooldown = 0.65f;
	float HitReaction = 0.0f;
	int32 ShotsLeft = 0;
	bool bBlade = false;
	bool bBossReinforcement = false;
};
