#include "PulseCharacter.h"

#include "PulseAnimInstance.h"
#include "PulseAssets.h"
#include "PulseGameMode.h"
#include "PulseImpactEffect.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	struct FWeaponTuning
	{
		int32 Capacity;
		int32 EmergencyRounds;
		float FireInterval;
		float ReloadSeconds;
		float HipDamage;
		float AimDamage;
	};

	constexpr FWeaponTuning Carbine{16, 16, 0.165f, 1.32f, 28.0f, 34.0f};
	constexpr FWeaponTuning Sniper{5, 5, 0.95f, 1.85f, 72.0f, 98.0f};
	const FLinearColor PulseBlue(0.10f, 0.73f, 1.0f);
	const FLinearColor SniperGold(1.0f, 0.57f, 0.19f);
}

APulseCharacter::APulseCharacter()
{
	CarbineAmmo = {Carbine.Capacity, 96};
	SniperAmmo = {Sniper.Capacity, 15};
	PrimaryActorTick.bCanEverTick = true;
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
	GetCharacterMovement()->SetCrouchedHalfHeight(72.0f);
	GetCharacterMovement()->MaxWalkSpeedCrouched = 175.0f;
	GetCameraBoom()->TargetArmLength = 305.0f;
	GetCameraBoom()->SocketOffset = FVector(0, 71, 21);
	GetCameraBoom()->SetRelativeLocation(FVector(0, 0, 50));
	GetCameraBoom()->ProbeSize = 10.0f;
	GetFollowCamera()->SetFieldOfView(82.0f);
	GetFollowCamera()->PostProcessSettings.bOverride_AutoExposureBias = true;
	GetFollowCamera()->PostProcessSettings.AutoExposureBias = -0.75f;
	GetFollowCamera()->PostProcessSettings.bOverride_AutoExposureMinBrightness = true;
	GetFollowCamera()->PostProcessSettings.bOverride_AutoExposureMaxBrightness = true;
	GetFollowCamera()->PostProcessSettings.AutoExposureMinBrightness = 3.8f;
	GetFollowCamera()->PostProcessSettings.AutoExposureMaxBrightness = 3.8f;
	GetFollowCamera()->PostProcessSettings.bOverride_BloomIntensity = true;
	GetFollowCamera()->PostProcessSettings.BloomIntensity = 0.36f;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Manny(
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	GetMesh()->SetSkeletalMeshAsset(Manny.Object);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -96), FRotator(0, -90, 0));
	GetMesh()->SetAnimInstanceClass(UPulseAnimInstance::StaticClass());
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	static ConstructorHelpers::FObjectFinder<UInputAction> MoveAsset(TEXT("/Game/Input/Actions/IA_Move.IA_Move"));
	static ConstructorHelpers::FObjectFinder<UInputAction> LookAsset(TEXT("/Game/Input/Actions/IA_Look.IA_Look"));
	static ConstructorHelpers::FObjectFinder<UInputAction> MouseAsset(TEXT("/Game/Input/Actions/IA_MouseLook.IA_MouseLook"));
	static ConstructorHelpers::FObjectFinder<UInputAction> JumpAsset(TEXT("/Game/Input/Actions/IA_Jump.IA_Jump"));
	MoveAction = MoveAsset.Object;
	LookAction = LookAsset.Object;
	MouseLookAction = MouseAsset.Object;
	JumpAction = JumpAsset.Object;

	Rifle = CreateDefaultSubobject<USceneComponent>(TEXT("Rifle"));
	Rifle->SetupAttachment(GetMesh(), TEXT("hand_r"));
	Rifle->SetAbsolute(false, true, false);
	CarbineModel = CreateDefaultSubobject<USceneComponent>(TEXT("CarbineModel"));
	CarbineModel->SetupAttachment(Rifle);
	SniperModel = CreateDefaultSubobject<USceneComponent>(TEXT("SniperModel"));
	SniperModel->SetupAttachment(Rifle);
	Muzzle = CreateDefaultSubobject<USceneComponent>(TEXT("Muzzle"));
	Muzzle->SetupAttachment(Rifle);
	Muzzle->SetRelativeLocation(FVector(41, 0, 5));
	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
	Flash->SetupAttachment(Muzzle);
	Flash->SetLightColor(FColor(70, 180, 255));
	Flash->SetAttenuationRadius(250);
	Flash->SetIntensity(3000);
	Flash->SetCastShadows(false);
	Flash->SetVisibility(false);
	FlashMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlashMesh"));
	FlashMesh->SetupAttachment(Muzzle);
	FlashMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlashMesh->SetCastShadow(false);
	FlashMesh->SetRelativeScale3D(FVector(0.14, 0.055, 0.055));
	FlashMesh->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<USoundBase> Shot(TEXT("/Game/Pulse/Audio/S_PulseShot.S_PulseShot"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Reload(TEXT("/Game/Pulse/Audio/S_CellSwap.S_CellSwap"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Hit(TEXT("/Game/Pulse/Audio/S_Confirm.S_Confirm"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Empty(TEXT("/Game/Pulse/Audio/S_Dry.S_Dry"));
	ShotSound = Shot.Object;
	ReloadSound = Reload.Object;
	HitSound = Hit.Object;
	EmptySound = Empty.Object;
}

void APulseCharacter::BeginPlay()
{
	Super::BeginPlay();
	BuildWeapons();
	UpdateRifleDirection();
	UpdateMovement();
}

void APulseCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = InputSubsystem.Get())
	{
		if (CombatMappings)
		{
			Subsystem->RemoveMappingContext(CombatMappings);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void APulseCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	if (APlayerController* Player = Cast<APlayerController>(GetController()); Player && Player->IsLocalController())
	{
		FInputModeGameOnly InputMode;
		InputMode.SetConsumeCaptureMouseDown(false);
		Player->SetInputMode(InputMode);
		Player->SetShowMouseCursor(false);
	}
}

void APulseCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
	Super::SetupPlayerInputComponent(Input);
	UEnhancedInputComponent* Enhanced = Cast<UEnhancedInputComponent>(Input);
	APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Enhanced || !Player)
	{
		return;
	}

	UEnhancedInputLocalPlayerSubsystem* Subsystem =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player->GetLocalPlayer());
	if (!Subsystem)
	{
		return;
	}

	if (CombatMappings)
	{
		Subsystem->RemoveMappingContext(CombatMappings);
	}
	InputSubsystem = Subsystem;
	CombatMappings = NewObject<UInputMappingContext>(this);
	const auto Bind = [this, Enhanced](const FKey Key, const FName Name,
		void (APulseCharacter::*Press)(), void (APulseCharacter::*Release)())
	{
		UInputAction* Action = NewObject<UInputAction>(CombatMappings, Name);
		CombatMappings->MapKey(Action, Key);
		if (Press)
		{
			Enhanced->BindAction(Action, ETriggerEvent::Started, this, Press);
		}
		if (Release)
		{
			Enhanced->BindAction(Action, ETriggerEvent::Completed, this, Release);
			if (Press)
			{
				Enhanced->BindAction(Action, ETriggerEvent::Canceled, this, Release);
			}
		}
	};

	Bind(EKeys::RightMouseButton, TEXT("Aim"), &APulseCharacter::BeginAim, &APulseCharacter::EndAim);
	Bind(EKeys::LeftMouseButton, TEXT("Fire"), &APulseCharacter::BeginFire, &APulseCharacter::EndFire);
	Bind(EKeys::MouseScrollUp, TEXT("ZoomIn"), &APulseCharacter::ZoomIn, nullptr);
	Bind(EKeys::MouseScrollDown, TEXT("ZoomOut"), &APulseCharacter::ZoomOut, nullptr);
	Bind(EKeys::R, TEXT("Recharge"), &APulseCharacter::BeginReload, nullptr);
	Bind(EKeys::One, TEXT("EquipCarbine"), &APulseCharacter::EquipCarbine, nullptr);
	Bind(EKeys::Two, TEXT("EquipSniper"), &APulseCharacter::EquipSniper, nullptr);
	UInputAction* CrouchAction = NewObject<UInputAction>(CombatMappings, TEXT("Crouch"));
	CombatMappings->MapKey(CrouchAction, EKeys::LeftShift);
	CombatMappings->MapKey(CrouchAction, EKeys::RightShift);
	Enhanced->BindAction(CrouchAction, ETriggerEvent::Started, this, &APulseCharacter::BeginCrouch);
	Enhanced->BindAction(CrouchAction, ETriggerEvent::Completed, this, &APulseCharacter::EndCrouch);
	Enhanced->BindAction(CrouchAction, ETriggerEvent::Canceled, this, &APulseCharacter::EndCrouch);
	Bind(EKeys::LeftControl, TEXT("Sprint"), &APulseCharacter::BeginSprint, &APulseCharacter::EndSprint);
	Input->BindKey(EKeys::BackSpace, IE_Pressed, this, &APulseCharacter::OnRestartKeyPressed);
	Input->BindKey(EKeys::BackSpace, IE_Released, this, &APulseCharacter::OnRestartKeyReleased);

	const auto AddTemplateMapping = [Subsystem](const TCHAR* Path)
	{
		if (UInputMappingContext* Mapping = LoadObject<UInputMappingContext>(nullptr, Path))
		{
			Subsystem->AddMappingContext(Mapping, 0);
		}
	};
	AddTemplateMapping(TEXT("/Game/Input/IMC_Default.IMC_Default"));
	AddTemplateMapping(TEXT("/Game/Input/IMC_MouseLook.IMC_MouseLook"));
	Subsystem->AddMappingContext(CombatMappings, 1);
}

void APulseCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AimAlpha = FMath::FInterpTo(AimAlpha, bAiming ? 1.0f : 0.0f, DeltaSeconds, 12.0f);
	const float TargetFov = !bAiming ? 82.0f : (IsDeepZoom() ? 24.5f : 58.0f);
	UCameraComponent* Camera = GetFollowCamera();
	Camera->PostProcessSettings.AutoExposureBias = FMath::FInterpTo(
		Camera->PostProcessSettings.AutoExposureBias, SectorExposure, DeltaSeconds, 3.0f);
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFov, DeltaSeconds, 13.0f));
	GetCameraBoom()->TargetArmLength = FMath::Lerp(305.0f, 175.0f, AimAlpha);
	GetCameraBoom()->SocketOffset = FMath::Lerp(FVector(0, 71, 21), FVector(0, 61, 13), AimAlpha);
	UpdateRifleDirection();

	if (Flash->IsVisible() && Now() >= FlashUntil)
	{
		Flash->SetVisibility(false);
		FlashMesh->SetVisibility(false);
	}
	if (IsReloading() && Now() >= ReloadUntil)
	{
		FinishReload();
	}
	if (!bMissionEnded)
	{
		RefillEmptyWeapon(CarbineAmmo, Carbine.EmergencyRounds);
		RefillEmptyWeapon(SniperAmmo, Sniper.EmergencyRounds);
	}
	if (bFireHeld && !bSniperEquipped && Now() >= CarbineAmmo.NextShot)
	{
		Fire();
	}
}

void APulseCharacter::DoLook(float Yaw, float Pitch)
{
	const float Sensitivity = FMath::Lerp(1.0f, IsDeepZoom() ? 0.24f : 0.65f, AimAlpha);
	Super::DoLook(Yaw * Sensitivity, Pitch * Sensitivity);
}

void APulseCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	LandPoseUntil = Now() + 0.16f;
}

void APulseCharacter::BuildWeapons()
{
	Rifle->SetRelativeLocation(FVector(2, 1, 0));
	UMaterialInstanceDynamic* Frame = Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.032f, 0.06f, 0.08f), 1, 0.74f);
	UMaterialInstanceDynamic* Shell = Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.18f, 0.30f, 0.36f), 1, 0.55f);
	UMaterialInstanceDynamic* Cell = Pulse::MakeMaterial(this, Pulse::Emissive(), PulseBlue, 3.0f);
	UStaticMesh* ImportedBody = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Pulse/Models/SM_PulseCarbine.SM_PulseCarbine"));
	const auto Part = [this](USceneComponent* Parent, UStaticMesh* Shape, UMaterialInterface* Material,
		FVector Position, FVector Scale, FRotator Rotation = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
		Mesh->SetupAttachment(Parent);
		Mesh->SetStaticMesh(Shape);
		Mesh->SetRelativeLocation(Position);
		Mesh->SetRelativeScale3D(Scale);
		Mesh->SetRelativeRotation(Rotation);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetMaterial(0, Material);
		Mesh->RegisterComponent();
	};

	if (ImportedBody)
	{
		Part(CarbineModel, ImportedBody, Shell, FVector::ZeroVector, FVector::OneVector);
	}
	else
	{
		Part(CarbineModel, Pulse::Cube(), Shell, FVector(11, 0, 5), FVector(0.42, 0.075, 0.10));
	}
	UStaticMesh* Cube = Pulse::Cube();
	UStaticMesh* Cylinder = Pulse::Cylinder();
	const FRotator BarrelAxis(90, 0, 0);
	Part(CarbineModel, Cube, Frame, FVector(-12, 0, 2), FVector(0.22, 0.057, 0.058));
	Part(CarbineModel, Cube, Frame, FVector(9, 0, -3), FVector(0.086, 0.065, 0.135), FRotator(12, 0, 0));
	Part(CarbineModel, Cube, Cell, FVector(18, 4.1, 5.5), FVector(0.154, 0.008, 0.024));
	Part(CarbineModel, Cube, Cell, FVector(18, -4.1, 5.5), FVector(0.154, 0.008, 0.024));
	Part(CarbineModel, Cylinder, Frame, FVector(35, 0, 5), FVector(0.043, 0.043, 0.12), BarrelAxis);
	Part(CarbineModel, Cylinder, Shell, FVector(8, 0, 14), FVector(0.081, 0.081, 0.14), BarrelAxis);
	Part(CarbineModel, Cylinder, Cell, FVector(1, 0, 14), FVector(0.047, 0.047, 0.006), BarrelAxis);

	UMaterialInstanceDynamic* SniperShell = Pulse::MakeMaterial(this, Pulse::Surface(),
		FLinearColor(0.28f, 0.17f, 0.095f), 1.0f, 0.65f);
	UMaterialInstanceDynamic* SniperLens = Pulse::MakeMaterial(this, Pulse::Emissive(), SniperGold, 3.3f);
	UStaticMesh* Chassis = Pulse::Panel();
	Part(SniperModel, Chassis ? Chassis : Cube, SniperShell, FVector(10, 0, 5), FVector(0.52, 0.09, 0.115));
	Part(SniperModel, Cube, Frame, FVector(-20, 0, 2), FVector(0.29, 0.06, 0.073));
	Part(SniperModel, Cube, Frame, FVector(6, 0, -3), FVector(0.10, 0.076, 0.14));
	Part(SniperModel, Cylinder, Frame, FVector(47, 0, 5), FVector(0.038, 0.038, 0.46), BarrelAxis);
	Part(SniperModel, Cylinder, SniperShell, FVector(70, 0, 5), FVector(0.067, 0.067, 0.10), BarrelAxis);
	Part(SniperModel, Cube, SniperShell, FVector(11, 0, 12), FVector(0.18, 0.065, 0.09));
	Part(SniperModel, Cylinder, Frame, FVector(9, 0, 18), FVector(0.092, 0.092, 0.32), BarrelAxis);
	Part(SniperModel, Cylinder, SniperShell, FVector(23, 0, 18), FVector(0.128, 0.128, 0.10), BarrelAxis);
	Part(SniperModel, Cylinder, SniperLens, FVector(28.1, 0, 18), FVector(0.097, 0.097, 0.009), BarrelAxis);
	Part(SniperModel, Cylinder, SniperLens, FVector(-7.1, 0, 18), FVector(0.066, 0.066, 0.009), BarrelAxis);
	SniperModel->SetVisibility(false, true);
	FlashMesh->SetStaticMesh(Pulse::Sphere());
	FlashMesh->SetMaterial(0, Pulse::MakeMaterial(this, Pulse::Emissive(), PulseBlue, 15.0f));
}

void APulseCharacter::EquipCarbine() { SwitchWeapon(false); }
void APulseCharacter::EquipSniper() { SwitchWeapon(true); }

void APulseCharacter::SwitchWeapon(bool bEquipSniper)
{
	if (bMissionEnded || bSniperEquipped == bEquipSniper)
	{
		return;
	}

	ReloadUntil = 0.0f;
	FirePoseUntil = 0.0f;
	EndFire();
	bDeepZoom = false;
	bSniperEquipped = bEquipSniper;
	WeaponReadyAt = Now() + 0.25f;
	CarbineModel->SetVisibility(!bSniperEquipped, true);
	SniperModel->SetVisibility(bSniperEquipped, true);
	Muzzle->SetRelativeLocation(FVector(bSniperEquipped ? 75.5f : 41.0f, 0, 5));
	Flash->SetLightColor(bSniperEquipped ? FColor(255, 153, 52) : FColor(70, 180, 255));
	if (UMaterialInstanceDynamic* FlashMaterial = Cast<UMaterialInstanceDynamic>(FlashMesh->GetMaterial(0)))
	{
		FlashMaterial->SetVectorParameterValue(TEXT("Tint"), bSniperEquipped ? SniperGold : PulseBlue);
	}
	Flash->SetVisibility(false);
	FlashMesh->SetVisibility(false);
	if (GetMagazine() == 0)
	{
		BeginReload();
	}
}

void APulseCharacter::UpdateRifleDirection()
{
	const FRotator AimRotation = GetBaseAimRotation();
	const bool bTrackAim = bAiming || bFireHeld;
	const float Pitch = bTrackAim ? FMath::Clamp(FRotator::NormalizeAxis(AimRotation.Pitch), -65.0f, 65.0f) : 0.0f;
	const float ReloadTilt = IsReloading() ? 26.0f * FMath::Sin(UE_PI * GetReloadProgress()) : 0.0f;
	Rifle->SetWorldRotation(FRotator(Pitch + ReloadTilt, bTrackAim ? AimRotation.Yaw : GetActorRotation().Yaw, -ReloadTilt));
}

void APulseCharacter::BeginAim()
{
	if (!bMissionEnded)
	{
		bAiming = true;
		UpdateMovement();
	}
}

void APulseCharacter::EndAim()
{
	bAiming = false;
	bDeepZoom = false;
	UpdateMovement();
}

void APulseCharacter::ZoomIn()
{
	if (bAiming)
	{
		bDeepZoom = true;
	}
}

void APulseCharacter::ZoomOut()
{
	bDeepZoom = false;
}

void APulseCharacter::BeginFire()
{
	if (!bMissionEnded)
	{
		bFireHeld = true;
		Fire();
	}
}

void APulseCharacter::EndFire()
{
	bFireHeld = false;
	UpdateMovement();
}

void APulseCharacter::Fire()
{
	FWeaponAmmo& Ammo = GetAmmo();
	const float FireTime = Now();
	if (IsReloading() || bMissionEnded || !GetController() || FireTime < WeaponReadyAt || FireTime < Ammo.NextShot)
	{
		return;
	}
	if (Ammo.Magazine == 0)
	{
		Ammo.NextShot = FireTime + 0.35f;
		if (Ammo.Reserve > 0)
		{
			BeginReload();
		}
		else
		{
			Pulse::PlaySound(this, EmptySound, GetActorLocation(), 0.45f);
			EndFire();
		}
		return;
	}

	const FWeaponTuning& Tuning = bSniperEquipped ? Sniper : Carbine;
	Ammo.NextShot = FireTime + Tuning.FireInterval;
	FirePoseUntil = FireTime + 0.105f;
	FlashUntil = FireTime + (bSniperEquipped ? 0.064f : 0.045f);
	--Ammo.Magazine;
	++Shots;
	UpdateMovement();

	FVector ViewLocation;
	FRotator ViewRotation;
	if (const APlayerController* Player = Cast<APlayerController>(GetController()))
	{
		Player->GetPlayerViewPoint(ViewLocation, ViewRotation);
	}
	else
	{
		ViewLocation = GetFollowCamera()->GetComponentLocation();
		ViewRotation = GetFollowCamera()->GetComponentRotation();
	}

	const FVector Direction = ViewRotation.Vector();
	const float Spread = bAiming ? 0.0f : (bSniperEquipped ? 1.2f : 0.65f);
	const FVector End = ViewLocation + FMath::VRandCone(Direction, FMath::DegreesToRadians(Spread)) * 14000.0f;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(PulseFire), true, this);
	FHitResult CameraHit;
	GetWorld()->LineTraceSingleByChannel(CameraHit, ViewLocation, End, ECC_Visibility, Query);
	const FVector AimPoint = CameraHit.bBlockingHit ? CameraHit.ImpactPoint : End;
	const FVector BarrelDirection = (AimPoint - Rifle->GetComponentLocation()).GetSafeNormal();
	if (FVector::DotProduct(BarrelDirection, Direction) > 0.5)
	{
		Rifle->SetWorldRotation(BarrelDirection.Rotation());
	}
	const FVector MuzzleLocation = Muzzle->GetComponentLocation();
	const FVector TraceEnd = AimPoint + (AimPoint - MuzzleLocation).GetSafeNormal() * 3.0f;
	FHitResult WeaponHit;
	const FVector Receiver = Rifle->GetComponentLocation();
	const bool bBlockedAtMuzzle = GetWorld()->LineTraceSingleByChannel(WeaponHit, Receiver, MuzzleLocation, ECC_Visibility, Query);
	if (!bBlockedAtMuzzle)
	{
		GetWorld()->LineTraceSingleByChannel(WeaponHit, MuzzleLocation, TraceEnd, ECC_Visibility, Query);
	}
	const FVector BeamEnd = WeaponHit.bBlockingHit ? WeaponHit.ImpactPoint : AimPoint;
	bool bEnemyHit = false;
	if (AActor* Target = WeaponHit.GetActor(); Target && Target->ActorHasTag(Pulse::DamageableTag))
	{
		if (UGameplayStatics::ApplyPointDamage(Target, bAiming ? Tuning.AimDamage : Tuning.HipDamage,
			Direction, WeaponHit, GetController(), this, nullptr) > 0)
		{
			bEnemyHit = true;
			APulseImpactEffect::SpawnHit(*GetWorld(), WeaponHit);
			++Hits;
			HitUntil = Now() + 0.22f;
			Pulse::PlaySound(this, HitSound, GetActorLocation(), 0.45f);
		}
	}
	const FLinearColor& ShotColor = bSniperEquipped ? SniperGold : PulseBlue;
	Pulse::ShowBeam(*GetWorld(), bBlockedAtMuzzle ? Receiver : MuzzleLocation, BeamEnd,
		ShotColor, bSniperEquipped ? 2.1f : 1.0f, bSniperEquipped ? 0.09f : 0.05f);
	if (WeaponHit.bBlockingHit && !bEnemyHit)
	{
		Pulse::ShowBeam(*GetWorld(), BeamEnd, BeamEnd + WeaponHit.ImpactNormal * 23,
			ShotColor, 2.6f, 0.09f);
	}
	Flash->SetVisibility(true);
	FlashMesh->SetVisibility(true);
	const float ShotPitch = bSniperEquipped ? 0.70f : FMath::FRandRange(0.95f, 1.05f);
	Pulse::PlaySound(this, ShotSound, MuzzleLocation, bSniperEquipped ? 0.82f : 0.68f, ShotPitch);
}

void APulseCharacter::BeginReload()
{
	const FWeaponTuning& Tuning = bSniperEquipped ? Sniper : Carbine;
	if (GetReserve() <= 0 || GetMagazine() >= Tuning.Capacity || IsReloading() || bMissionEnded)
	{
		return;
	}
	ReloadUntil = Now() + Tuning.ReloadSeconds;
	UpdateMovement();
	Pulse::PlaySound(this, ReloadSound, GetActorLocation(), 0.7f);
}

void APulseCharacter::FinishReload()
{
	FWeaponAmmo& Ammo = GetAmmo();
	const int32 Capacity = bSniperEquipped ? Sniper.Capacity : Carbine.Capacity;
	const int32 Transfer = FMath::Min(Ammo.Reserve, Capacity - Ammo.Magazine);
	Ammo.Magazine += Transfer;
	Ammo.Reserve -= Transfer;
	ReloadUntil = 0;
	UpdateMovement();
}

void APulseCharacter::BeginCrouch()
{
	if (!bMissionEnded)
	{
		Crouch();
	}
}

void APulseCharacter::EndCrouch()
{
	UnCrouch();
}

void APulseCharacter::BeginSprint()
{
	bSprintHeld = !bMissionEnded;
	UpdateMovement();
}

void APulseCharacter::EndSprint()
{
	bSprintHeld = false;
	UpdateMovement();
}

void APulseCharacter::UpdateMovement()
{
	const bool bFaceView = bAiming || bFireHeld;
	GetCharacterMovement()->bOrientRotationToMovement = !bFaceView;
	GetCharacterMovement()->bUseControllerDesiredRotation = bFaceView;
	GetCharacterMovement()->MaxWalkSpeed = bAiming ? 225.0f : (IsSprinting() && !bFireHeld ? 650.0f : 475.0f);
}

float APulseCharacter::TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer)
{
	if (bMissionEnded || Damage <= 0.0f)
	{
		return 0.0f;
	}

	const float Applied = FMath::Min(Damage, Health);
	Health -= Applied;
	DamageUntil = Now() + 0.36f;
	if (IsDefeated())
	{
		if (APulseGameMode* Mode = GetWorld()->GetAuthGameMode<APulseGameMode>())
		{
			Mode->FinishMission(false);
		}
	}
	return Applied;
}

void APulseCharacter::EndMission()
{
	bMissionEnded = true;
	EndFire();
	EndAim();
	EndSprint();
	ReloadUntil = 0;
	GetCharacterMovement()->DisableMovement();
	if (APlayerController* Player = Cast<APlayerController>(GetController()))
	{
		Player->SetIgnoreLookInput(true);
	}
}

void APulseCharacter::AddCarbineReserve(int32 Rounds) { CarbineAmmo.Reserve += Rounds; }

void APulseCharacter::RefillEmptyWeapon(FWeaponAmmo& Ammo, int32 Rounds)
{
	if (Ammo.Magazine == 0 && Ammo.Reserve == 0)
	{
		Ammo.Reserve = Rounds;
		Ammo.RefillNoticeUntil = Now() + 3.0f;
		if (&Ammo == &GetAmmo())
		{
			BeginReload();
		}
	}
}

int32 APulseCharacter::GetEmergencyRefill() const
{
	return Now() < GetAmmo().RefillNoticeUntil ? (bSniperEquipped ? Sniper.EmergencyRounds : Carbine.EmergencyRounds) : 0;
}

void APulseCharacter::OnRestartKeyPressed()
{
	bRestartKeyPressed = true;
}

void APulseCharacter::OnRestartKeyReleased()
{
	if (!bRestartKeyPressed)
	{
		return;
	}

	bRestartKeyPressed = false;
	if (APulseGameMode* Mode = GetWorld()->GetAuthGameMode<APulseGameMode>())
	{
		Mode->RestartMission();
	}
}

float APulseCharacter::Now() const { return GetWorld()->GetTimeSeconds(); }
float APulseCharacter::GetFireRecoilAlpha() const { return FMath::Clamp((FirePoseUntil - Now()) / 0.105f, 0.0f, 1.0f); }

void APulseCharacter::PrepareForEncounter(int32 MinimumReserve)
{
	RestoreShieldAtLeast(MaxHealth);
	CarbineAmmo.Reserve = FMath::Max(CarbineAmmo.Reserve, MinimumReserve);
}

void APulseCharacter::RestoreShieldAtLeast(float MinimumHealth)
{
	Health = FMath::Clamp(FMath::Max(Health, MinimumHealth), 0.0f, MaxHealth);
	DamageUntil = 0.0f;
	ShieldRestoredUntil = Now() + 2.5f;
}
bool APulseCharacter::HasRecentShieldRestore() const { return Now() < ShieldRestoredUntil; }
bool APulseCharacter::IsPlayingLandingAnimation() const { return Now() < LandPoseUntil; }
float APulseCharacter::GetHitMarker() const { return FMath::Clamp((HitUntil - Now()) / 0.22f, 0.f, 1.f); }
float APulseCharacter::GetDamageFlash() const { return FMath::Clamp((DamageUntil - Now()) / 0.36f, 0.f, 1.f); }
float APulseCharacter::GetReloadProgress() const
{
	const float ReloadSeconds = bSniperEquipped ? Sniper.ReloadSeconds : Carbine.ReloadSeconds;
	return IsReloading() ? FMath::Clamp(1.0f - (ReloadUntil - Now()) / ReloadSeconds, 0.f, 1.f) : 0.0f;
}
