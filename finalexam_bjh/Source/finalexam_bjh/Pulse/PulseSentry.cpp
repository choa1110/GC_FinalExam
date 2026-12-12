#include "PulseSentry.h"

#include "PulseAssets.h"
#include "PulseCharacter.h"
#include "PulseDrone.h"
#include "PulseGameMode.h"
#include "PulseImpactEffect.h"
#include "PulseRelay.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

namespace
{
	const FLinearColor Violet(0.57f, 0.12f, 1.0f);
	const FLinearColor ChargeRed(1.0f, 0.15f, 0.08f);
	const FLinearColor GuardTeal(0.12f, 0.75f, 0.98f);
}

APulseSentry::APulseSentry()
{
	Tags.Add(Pulse::DamageableTag);
	PrimaryActorTick.bCanEverTick = true;
	Target = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Target"));
	SetRootComponent(Target);
	Target->InitCapsuleSize(40.0f, 99.0f);
	Target->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Target->SetCollisionResponseToAllChannels(ECR_Ignore);
	Target->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Target->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);

	Model = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SentryModel"));
	Model->SetupAttachment(Target);
	Model->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple")));
	Model->SetRelativeLocationAndRotation(FVector(0, 0, -96), FRotator(0, -90, 0));
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Model->SetCastShadow(false);

	Beacon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visor"));
	Beacon->SetupAttachment(Target);
	Beacon->SetStaticMesh(Pulse::Sphere());
	Beacon->SetRelativeLocation(FVector(27, 0, 52));
	Beacon->SetRelativeScale3D(FVector(0.085, 0.22, 0.09));
	Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beacon->SetCastShadow(false);

	Weapon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HandWeapon"));
	Weapon->SetupAttachment(Model, TEXT("hand_r"));
	Weapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Weapon->SetCastShadow(false);
}

void APulseSentry::BeginPlay()
{
	Super::BeginPlay();
	Origin = GetActorLocation();
	PatrolAnimation = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd.MF_Unarmed_Jog_Fwd"));
	AimAnimation = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Characters/Mannequins/Anims/Rifle/MF_Rifle_Idle_ADS.MF_Rifle_Idle_ADS"));
	StrikeAnimation = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"));
	IdleAnimation = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
	DeathAnimation = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Back_01.MM_Death_Back_01"));
	ChargeSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Pulse/Audio/S_DroneCharge.S_DroneCharge"));
	DisableSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Pulse/Audio/S_DroneDown.S_DroneDown"));
	BeaconMaterial = Pulse::MakeMaterial(this, Pulse::Emissive(), Violet, 4.0f);
	Beacon->SetMaterial(0, BeaconMaterial);
	Model->PlayAnimation(PatrolAnimation, true);
}

void APulseSentry::Guard(APulseRelay* Relay, bool bInBlade)
{
	bBlade = bInBlade;
	MaxHealth = bBlade ? 136.0f : 166.0f;
	Health = MaxHealth;
	if (!bBlade)
	{
		Model->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr,
			TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));
	}
	const FLinearColor Color = bBlade ? Violet : GuardTeal;
	BeaconMaterial->SetVectorParameterValue(TEXT("Tint"), Color);
	Weapon->SetStaticMesh(Pulse::Cube());
	Weapon->SetRelativeLocation(FVector(bBlade ? 22.0f : 9.0f, 0, 0));
	Weapon->SetRelativeScale3D(bBlade ? FVector(0.56, 0.036, 0.095) : FVector(0.28, 0.12, 0.11));
	Weapon->SetMaterial(0, BeaconMaterial);
	Model->SetMaterial(0, Pulse::MakeMaterial(this, Pulse::Surface(),
		bBlade ? FLinearColor(0.24f, 0.07f, 0.37f) : FLinearColor(0.07f, 0.25f, 0.32f), 1.0f, 0.25f));
	SetAction(EAction::Moving, 0.0f);
	ProtectedRelay = Relay;
	if (Relay)
	{
		Relay->SetShielded(true);
	}
}

void APulseSentry::JoinBossEncounter()
{
	Guard(nullptr, false);
	bBossReinforcement = true;
	MaxHealth = 72.0f;
	Health = MaxHealth;
	Cooldown = 0.85f;
}

void APulseSentry::SetAction(EAction NewAction, float Duration)
{
	Action = NewAction;
	ActionTime = Duration;
	BeaconMaterial->SetVectorParameterValue(TEXT("Tint"),
		NewAction == EAction::Windup ? ChargeRed : (bBlade ? Violet : GuardTeal));
	if (NewAction == EAction::Moving)
	{
		Model->PlayAnimation(PatrolAnimation, true);
		Model->SetPlayRate(bBlade ? 1.08f : 0.76f);
	}
	else if (NewAction == EAction::Windup || NewAction == EAction::Recover)
	{
		Model->PlayAnimation(bBlade ? IdleAnimation : AimAnimation, true);
	}
	else if (bBlade)
	{
		Model->PlayAnimation(StrikeAnimation, false);
	}
}

void APulseSentry::MoveToward(const FVector& Goal, float Speed, float DeltaSeconds)
{
	const FVector Direction = (Goal - GetActorLocation()).GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		return;
	}
	FHitResult Block;
	AddActorWorldOffset(Direction * Speed * DeltaSeconds, true, &Block);
	FVector Facing = Direction;
	if (Block.bBlockingHit)
	{
		FVector Slide = FVector::VectorPlaneProject(Direction, Block.Normal).GetSafeNormal2D();
		if (Slide.IsNearlyZero())
		{
			Slide = FVector::CrossProduct(FVector::UpVector, Block.Normal).GetSafeNormal2D();
		}
		AddActorWorldOffset(Slide * Speed * DeltaSeconds, true);
		Facing = Slide;
	}
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Facing.Rotation(), DeltaSeconds, 10.0f));
}

void APulseSentry::FireBolt()
{
	const FVector Emitter = GetActorLocation() + FVector(0, 0, 43);
	const FVector Direction = (LockedTarget - Emitter).GetSafeNormal();
	FActorSpawnParameters Params;
	Params.Owner = this;
	if (APulseBolt* Bolt = GetWorld()->SpawnActor<APulseBolt>(Emitter + Direction * 44.0f, Direction.Rotation(), Params))
	{
		if (bBossReinforcement)
		{
			Bolt->Tags.Add(Pulse::ReinforcementBoltTag);
			Bolt->Launch(Direction, 1510.0f, 8.0f, FLinearColor(1.0f, 0.21f, 0.46f));
		}
		else
		{
			Bolt->Launch(Direction, 1750.0f, 13.0f, FLinearColor(1.0f, 0.15f, 0.42f));
		}
	}
}

void APulseSentry::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APulseGameMode* Mode = GetWorld()->GetAuthGameMode<APulseGameMode>();
	APulseCharacter* Player = Cast<APulseCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const EPulseMission NeededMission = bBossReinforcement ? EPulseMission::Boss : EPulseMission::Conduit;
	if (!Player || !Mode || Mode->GetMission() != NeededMission)
	{
		return;
	}
	const FVector Position = GetActorLocation();
	const FVector PlayerPosition = Player->GetActorLocation();
	const FVector Emitter = Position + FVector(0, 0, 43);
	HitReaction = FMath::FInterpTo(HitReaction, 0.0f, DeltaSeconds, 14.0f);
	Model->SetRelativeRotation(FRotator(0, -90, HitReaction));
	Cooldown -= DeltaSeconds;
	ActionTime -= DeltaSeconds;
	if (Action == EAction::Windup)
	{
		SetActorRotation(FRotator(0, (LockedTarget - Position).Rotation().Yaw, 0));
		if (ActionTime <= 0.0f)
		{
			LungeDirection = (LockedTarget - Position).GetSafeNormal2D();
			ShotsLeft = bBossReinforcement ? 2 : 3;
			SetAction(EAction::Strike, bBlade ? 0.24f : 0.0f);
		}
		return;
	}
	if (Action == EAction::Strike)
	{
		if (bBlade)
		{
			const float Step = FMath::Clamp(ActionTime + DeltaSeconds, 0.0f, DeltaSeconds);
			AddActorWorldOffset(LungeDirection * 1020.0f * Step, true);
			if (ActionTime <= 0.0f)
			{
				const FVector ToPlayer = PlayerPosition - GetActorLocation();
				FCollisionQueryParams Query(SCENE_QUERY_STAT(PulseSentrySlash), false, this);
				Query.AddIgnoredActor(Player);
				if (ToPlayer.SizeSquared2D() <= FMath::Square(138.0f) && FMath::Abs(ToPlayer.Z) < 112.0f
					&& !GetWorld()->LineTraceTestByChannel(GetActorLocation(), PlayerPosition, ECC_Visibility, Query))
				{
					UGameplayStatics::ApplyDamage(Player, 27.0f, nullptr, this, nullptr);
				}
				SetAction(EAction::Recover, 0.66f);
			}
		}
		else if (ActionTime <= 0.0f)
		{
			FireBolt();
			if (--ShotsLeft > 0)
			{
				LockedTarget = PlayerPosition;
				ActionTime = 0.19f;
			}
			else
			{
				SetAction(EAction::Recover, 0.92f);
			}
		}
		return;
	}
	if (Action == EAction::Recover)
	{
		if (ActionTime <= 0.0f)
		{
			SetAction(EAction::Moving, 0.0f);
			Cooldown = bBlade ? 0.25f : 0.42f;
		}
		return;
	}
	const bool bEngaged = FVector::DistSquared2D(PlayerPosition, Origin) < FMath::Square(2460.0f);
	const float AttackRange = bBlade ? 292.0f : 1800.0f;
	if (bEngaged && Cooldown <= 0.0f && FVector::DistSquared2D(PlayerPosition, Position) < FMath::Square(AttackRange))
	{
		FCollisionQueryParams Query(SCENE_QUERY_STAT(PulseSentrySight), false, this);
		Query.AddIgnoredActor(Player);
		if (!GetWorld()->LineTraceTestByChannel(Emitter, PlayerPosition, ECC_Visibility, Query))
		{
			LockedTarget = PlayerPosition;
			SetAction(EAction::Windup, bBossReinforcement ? 0.80f : (bBlade ? 0.53f : 0.64f));
			Pulse::PlaySound(this, ChargeSound, Emitter, 0.66f, bBlade ? 1.28f : 0.91f);
			return;
		}
		Cooldown = 0.16f;
	}
	Age += DeltaSeconds;
	const FVector Patrol = Origin + FVector(0, 230.0f * FMath::Sin(Age), 0);
	const bool bChasing = bBlade && bEngaged;
	MoveToward(bChasing ? PlayerPosition : Patrol, bChasing ? 550.0f : 255.0f, DeltaSeconds);
}

float APulseSentry::TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer)
{
	if (Health <= 0.0f || Damage <= 0.0f)
	{
		return 0.0f;
	}
	const float Applied = FMath::Min(Health, Damage);
	Health -= Applied;
	HitReaction = 10.0f;
	if (Health == 0.0f)
	{
		SetActorEnableCollision(false);
		SetActorTickEnabled(false);
		Beacon->SetVisibility(false);
		Model->PlayAnimation(DeathAnimation, false);
		APulseImpactEffect::SpawnDestruction(*GetWorld(), GetActorLocation() + FVector(0, 0, 43), 0.98f);
		Pulse::PlaySound(this, DisableSound, GetActorLocation(), 0.61f, 1.12f);
		if (APulseRelay* Relay = ProtectedRelay.Get())
		{
			Relay->SetShielded(false);
		}
		if (APulseGameMode* Mode = GetWorld()->GetAuthGameMode<APulseGameMode>())
		{
			Mode->RegisterDisabledSentry();
		}
		SetLifeSpan(1.1f);
	}
	return Applied;
}
