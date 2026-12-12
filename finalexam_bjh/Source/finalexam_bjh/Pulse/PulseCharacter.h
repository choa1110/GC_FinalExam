#pragma once

#include "CoreMinimal.h"
#include "finalexam_bjhCharacter.h"
#include "PulseCharacter.generated.h"

class UAnimSequence;
class UEnhancedInputComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputMappingContext;
class UPointLightComponent;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;

UCLASS()
class APulseCharacter : public Afinalexam_bjhCharacter
{
	GENERATED_BODY()

public:
	APulseCharacter();
	virtual void Tick(float DeltaSeconds) override;
	virtual void DoLook(float Yaw, float Pitch) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& Event,
		AController* InstigatorController, AActor* Causer) override;

	void AddCarbineReserve(int32 Rounds);
	void PrepareForEncounter(int32 MinimumReserve);
	void RestoreShieldAtLeast(float MinimumHealth);
	bool HasRecentShieldRestore() const;
	void SetSectorExposure(float Exposure) { SectorExposure = Exposure; }
	void EndMission();
	bool IsAiming() const { return bAiming; }
	bool IsDeepZoom() const { return bAiming && (bSniperEquipped || bDeepZoom); }
	bool IsSniperEquipped() const { return bSniperEquipped; }
	bool IsSprinting() const { return bSprintHeld && !bAiming && !IsReloading(); }
	bool IsReloading() const { return ReloadUntil > 0.0f; }
	bool IsDefeated() const { return Health <= 0.0f; }
	float GetFireRecoilAlpha() const;
	bool IsPlayingLandingAnimation() const;
	float GetAimAlpha() const { return AimAlpha; }
	float GetReloadProgress() const;
	float GetHitMarker() const;
	float GetDamageFlash() const;
	float GetHealth() const { return Health; }
	int32 GetMagazine() const { return GetAmmo().Magazine; }
	int32 GetReserve() const { return GetAmmo().Reserve; }
	int32 GetEmergencyRefill() const;
	int32 GetShots() const { return Shots; }
	int32 GetHits() const { return Hits; }

	static constexpr float MaxHealth = 100.0f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PawnClientRestart() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
	struct FWeaponAmmo
	{
		int32 Magazine = 0;
		int32 Reserve = 0;
		float NextShot = 0.0f;
		float RefillNoticeUntil = 0.0f;
	};

	FWeaponAmmo& GetAmmo() { return bSniperEquipped ? SniperAmmo : CarbineAmmo; }
	const FWeaponAmmo& GetAmmo() const { return bSniperEquipped ? SniperAmmo : CarbineAmmo; }
	void EquipCarbine();
	void EquipSniper();
	void SwitchWeapon(bool bEquipSniper);
	void RefillEmptyWeapon(FWeaponAmmo& Ammo, int32 Rounds);
	void BeginAim();
	void EndAim();
	void ZoomIn();
	void ZoomOut();
	void BeginFire();
	void EndFire();
	void Fire();
	void BeginReload();
	void FinishReload();
	void BeginCrouch();
	void EndCrouch();
	void BeginSprint();
	void EndSprint();
	void OnRestartKeyPressed();
	void OnRestartKeyReleased();
	void UpdateMovement();
	void BuildWeapons();
	void UpdateRifleDirection();
	float Now() const;

	UPROPERTY(VisibleAnywhere, Category = "Pulse|Weapon")
	TObjectPtr<USceneComponent> Rifle;
	UPROPERTY()
	TObjectPtr<USceneComponent> CarbineModel;
	UPROPERTY()
	TObjectPtr<USceneComponent> SniperModel;
	UPROPERTY(VisibleAnywhere, Category = "Pulse|Weapon")
	TObjectPtr<USceneComponent> Muzzle;
	UPROPERTY(VisibleAnywhere, Category = "Pulse|Weapon")
	TObjectPtr<UPointLightComponent> Flash;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> FlashMesh;
	UPROPERTY()
	TObjectPtr<UInputMappingContext> CombatMappings;
	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> InputSubsystem;
	UPROPERTY()
	TObjectPtr<USoundBase> ShotSound;
	UPROPERTY()
	TObjectPtr<USoundBase> ReloadSound;
	UPROPERTY()
	TObjectPtr<USoundBase> HitSound;
	UPROPERTY()
	TObjectPtr<USoundBase> EmptySound;

	FWeaponAmmo CarbineAmmo;
	FWeaponAmmo SniperAmmo;
	int32 Shots = 0;
	int32 Hits = 0;
	float Health = MaxHealth;
	float AimAlpha = 0.0f;
	float SectorExposure = -0.75f;
	float WeaponReadyAt = 0.0f;
	float ReloadUntil = 0.0f;
	float FirePoseUntil = 0.0f;
	float LandPoseUntil = 0.0f;
	float FlashUntil = 0.0f;
	float HitUntil = 0.0f;
	float DamageUntil = 0.0f;
	float ShieldRestoredUntil = 0.0f;
	bool bAiming = false;
	bool bDeepZoom = false;
	bool bSniperEquipped = false;
	bool bSprintHeld = false;
	bool bFireHeld = false;
	bool bMissionEnded = false;
	bool bRestartKeyPressed = false;
};
