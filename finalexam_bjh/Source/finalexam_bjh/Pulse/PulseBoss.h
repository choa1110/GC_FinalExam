#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PulseBoss.generated.h"

class APulseCharacter;
class ACameraActor;
class UPointLightComponent;
class APulseSentry;
class UInstancedStaticMeshComponent;
class UAnimSequence;
class UCapsuleComponent;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class USoundBase;
class USphereComponent;
class UStaticMeshComponent;

enum class EPulseBossState : uint8
{
	LaneWarning, LaneStrike, SweepWarning, HighWarning, GateWarning, Sweeping, BurstWarning, BurstStrike,
	LaserWarning, LaserDescending, LaserImpact, SummonWarning, Summoned,
	Vulnerable, Rebooting, Defeated
};

UCLASS()
class APulseBoss : public AActor
{
	GENERATED_BODY()

public:
	APulseBoss();
	void StartEncounter(const APulseCharacter& Player, const FTransform& Layout);
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;
	EPulseBossState GetState() const { return State; }
	EPulseBossState GetWaveType() const { return WaveType; }
	float GetHealthFraction() const { return Health / (bSecondPhase ? PhaseTwoHealth : PhaseOneHealth); }
	bool IsOverclocked() const { return bSecondPhase; }
	bool IsCrossfireActive() const { return CrossfireTime >= 0.0f; }
	int32 GetReinforcementCount() const;
	const TArray<TWeakObjectPtr<APulseSentry>>& GetReinforcements() const { return Reinforcements; }
	bool IsCoreOpen() const { return State == EPulseBossState::Vulnerable && CoreOpenAlpha >= 0.93f; }
	FVector GetCoreLocation() const;

protected:
	virtual void BeginPlay() override;

private:
	static constexpr float PhaseOneHealth = 330.0f;
	static constexpr float PhaseTwoHealth = 400.0f;
	static constexpr float RebootSeconds = 2.6f;
	static constexpr float LaserFallSeconds = 0.14f;
	static constexpr float LaserRadius = 255.0f;
	static constexpr float FloorStart = 8990.0f;
	static constexpr float FloorEnd = 11650.0f;
	static constexpr float LaneHalfWidth = 215.0f;
	static constexpr float BurstRadius = 435.0f;
	void StartAttack(const APulseCharacter& Player);
	void WarnSweep(EPulseBossState Type, float Delay);
	void PositionWave(float X);
	void BuildReactor();
	void UpdateReactor(float DeltaSeconds);
	void BeginDestruction();
	void UpdateDestruction(float DeltaSeconds);
	void WarnLane(float TargetY, float Delay);
	void WarnBurst(const FVector& LocalTarget, float Delay);
	void WarnLaser(const FVector& LocalTarget, float Delay);
	void DrawLaserColumn(float Progress);
	void StartCrossfire(const FVector& Target);
	void UpdateCrossfire(APulseCharacter& Player, const FVector& Position, float DeltaSeconds);
	void StopCrossfire();
	void SpawnReinforcements();
	void ClearReinforcements();
	void BeginReboot(APulseCharacter* Player);
	void UpdateReboot(float Charge);
	void ExposeCore();
	void UpdateChestShield(float DeltaSeconds);
	void ShowHazard(FVector Position, FVector Scale, FLinearColor Color, float Strength);

	UPROPERTY()
	TObjectPtr<USceneComponent> Chassis;
	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UCapsuleComponent> ArmorTarget;
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> WingPivots;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Armor;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> AlloyTrim;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Shutters;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Indicators;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Core;
	UPROPERTY()
	TObjectPtr<USphereComponent> CoreTarget;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hazard;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> GateWing;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Reactor;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ReactorMaterial;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> BurstZone;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> LaserColumn;
	struct FWallLaser
	{
		UStaticMeshComponent* Emitter = nullptr;
		UStaticMeshComponent* Beam = nullptr;
		UStaticMeshComponent* Highlight = nullptr;
		UStaticMeshComponent* Path = nullptr;
		FVector Start;
		FVector End;
	};
	FWallLaser WallLasers[2];
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> WallMaterial;
	float CrossfireTime = -1.0f;
	bool bCrossfireHit = false;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CoreMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> IndicatorMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> TrimMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> HazardMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> LaserMaterial;
	UPROPERTY()
	TObjectPtr<UAnimSequence> GuardPose;
	UPROPERTY()
	TObjectPtr<UAnimSequence> AttackPose;
	UPROPERTY()
	TObjectPtr<UAnimSequence> StrafeLeftPose;
	UPROPERTY()
	TObjectPtr<UAnimSequence> StrafeRightPose;
	UPROPERTY()
	TObjectPtr<UAnimSequence> DeathPose;
	UPROPERTY()
	TObjectPtr<USoundBase> ChargeSound;
	UPROPERTY()
	TObjectPtr<USoundBase> ImpactSound;

	TArray<TWeakObjectPtr<APulseSentry>> Reinforcements;
	UPROPERTY()
	TObjectPtr<ACameraActor> FinaleCamera;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> BlastLight;
	float DestructionTime = 0.0f;
	int32 NextBlast = 0;
	EPulseBossState State = EPulseBossState::LaneWarning;
	float Health = PhaseOneHealth;
	float TimeLeft = 0.0f;
	float LockedY = 0.0f;
	float WaveX = FloorEnd;
	float ExposureDamageRemaining = 0.0f;
	float CoreOpenAlpha = 0.0f;
	float SideTarget = 0.0f;
	float SummonX = 0.0f;
	FVector BurstCenter;
	FVector LocalOrigin;
	FTransform SectorTransform = FTransform::Identity;
	TArray<EPulseBossState> Patterns;
	EPulseBossState WaveType = EPulseBossState::SweepWarning;
	float ReactorAngle = 0.0f;
	FRotator RebootFacing = FRotator::ZeroRotator;
	int32 AttackPassesRemaining = 1;
	bool bMoveRight = false;
	bool bWaveHit = false;
	bool bSecondPhase = false;
};
