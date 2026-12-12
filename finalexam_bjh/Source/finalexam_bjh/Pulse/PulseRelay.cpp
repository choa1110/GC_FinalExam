#include "PulseRelay.h"

#include "PulseAssets.h"
#include "PulseCharacter.h"
#include "PulseDrone.h"
#include "PulseGameMode.h"
#include "PulseImpactEffect.h"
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
	const FLinearColor Amber(1.0f, 0.34f, 0.055f);
	const FLinearColor Violet(0.58f, 0.17f, 1.0f);
}

APulseRelay::APulseRelay()
{
	Tags.Add(Pulse::DamageableTag);
	PrimaryActorTick.bCanEverTick = true;
	Target = CreateDefaultSubobject<UCapsuleComponent>(TEXT("SubjectTarget"));
	SetRootComponent(Target);
	Target->InitCapsuleSize(43.0f, 101.0f);
	Target->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Target->SetCollisionResponseToAllChannels(ECR_Ignore);
	Target->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	Subject = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Subject"));
	Subject->SetupAttachment(Target);
	Subject->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple")));
	Subject->SetRelativeLocationAndRotation(FVector(0, 0, -100.0f), FRotator(0, -90, 0));
	Subject->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Subject->SetCastShadow(false);

	const auto Part = [this](const TCHAR* Name, FVector Location, FVector Scale)
	{
		UStaticMeshComponent* Piece = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Piece->SetupAttachment(Target);
		Piece->SetStaticMesh(Pulse::Cube());
		Piece->SetRelativeLocation(Location);
		Piece->SetRelativeScale3D(Scale);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCastShadow(false);
		return Piece;
	};
	StatusLight = Part(TEXT("HarnessLight"), FVector(29, 0, 45), FVector(0.045, 0.27, 0.070));
	Restraints.Add(Part(TEXT("LeftContainmentRail"), FVector(22, -58, 1), FVector(0.05, 0.045, 1.47)));
	Restraints.Add(Part(TEXT("RightContainmentRail"), FVector(22, 58, 1), FVector(0.05, 0.045, 1.47)));
}

void APulseRelay::BeginPlay()
{
	Super::BeginPlay();
	Idle = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
	Attack = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack"));
	Shutdown = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Back_01.MM_Death_Back_01"));
	ChargeSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Pulse/Audio/S_DroneCharge.S_DroneCharge"));
	CellMaterial = Pulse::MakeMaterial(this, Pulse::Emissive(), Amber, 2.5f);
	StatusLight->SetMaterial(0, CellMaterial);
	for (UStaticMeshComponent* Rail : Restraints)
	{
		Rail->SetMaterial(0, CellMaterial);
		Rail->SetVisibility(false);
	}
	Subject->PlayAnimation(Idle, true);
	NextCharge = GetWorld()->GetTimeSeconds() + 1.6f;
}

void APulseRelay::SetSubjectAppearance(int32 Index)
{
	if (Index == 1)
	{
		Subject->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr,
			TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));
	}
	const FLinearColor Suits[] = {
		FLinearColor(0.33f, 0.22f, 0.12f),
		FLinearColor(0.10f, 0.25f, 0.34f),
		FLinearColor(0.22f, 0.12f, 0.31f)
	};
	Subject->SetMaterial(0, Pulse::MakeMaterial(this, Pulse::Surface(), Suits[Index], 1.0f, 0.36f));
	Subject->PlayAnimation(Idle, true);
}

void APulseRelay::SetShielded(bool bShielded)
{
	bGuardShield = bShielded;
	CellMaterial->SetVectorParameterValue(TEXT("Tint"), bShielded ? Violet : Amber);
	for (UStaticMeshComponent* Rail : Restraints)
	{
		Rail->SetVisibility(bShielded);
	}
	NextCharge = GetWorld()->GetTimeSeconds() + 1.2f;
}

void APulseRelay::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APulseGameMode* Mode = GetWorld()->GetAuthGameMode<APulseGameMode>();
	const APulseCharacter* Player = Cast<APulseCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player || !Mode || Mode->GetMission() != EPulseMission::Conduit || bGuardShield)
	{
		return;
	}
	const FVector Origin = GetActorLocation() + FVector(0, 0, 52.0f);
	const FVector Aim = Player->GetActorLocation() + FVector(0, 0, 18.0f);
	const float Now = GetWorld()->GetTimeSeconds();
	const FRotator Facing(0, ((AttackAt > 0.0f ? LockedPosition : Aim) - Origin).Rotation().Yaw, 0);
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Facing, DeltaSeconds, 4.5f));
	if (AttackAt > 0.0f)
	{
		if (Now >= AttackAt)
		{
			const FVector Direction = (LockedPosition - Origin).GetSafeNormal();
			FActorSpawnParameters Params;
			Params.Owner = this;
			if (APulseBolt* Bolt = GetWorld()->SpawnActor<APulseBolt>(Origin + Direction * 42.0f, Direction.Rotation(), Params))
			{
				Bolt->Launch(Direction, 1340.0f, 12.0f, Amber);
			}
			if (--ShotsLeft > 0)
			{
				LockedPosition = Aim;
				AttackAt = Now + 0.28f;
				return;
			}
			Subject->PlayAnimation(Idle, true);
			CellMaterial->SetScalarParameterValue(TEXT("Strength"), 2.5f);
			AttackAt = 0.0f;
			NextCharge = Now + 2.15f;
		}
		return;
	}
	if (Now < NextCharge || FVector::DistSquared(Aim, Origin) > FMath::Square(1750.0f))
	{
		return;
	}
	FCollisionQueryParams Sight(SCENE_QUERY_STAT(PulseSubjectSight), false, this);
	Sight.AddIgnoredActor(Player);
	if (GetWorld()->LineTraceTestByChannel(Origin, Aim, ECC_Visibility, Sight))
	{
		NextCharge = Now + 0.18f;
		return;
	}
	LockedPosition = Aim;
	ShotsLeft = 2;
	AttackAt = Now + 0.85f;
	CellMaterial->SetScalarParameterValue(TEXT("Strength"), 7.0f);
	Subject->PlayAnimation(Attack, false);
	Pulse::PlaySound(this, ChargeSound, Origin, 0.55f, 0.92f);
}

float APulseRelay::TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer)
{
	APulseGameMode* Mode = GetWorld()->GetAuthGameMode<APulseGameMode>();
	if (!Mode || Mode->GetMission() != EPulseMission::Conduit || bGuardShield || Health <= 0.0f || Damage <= 0.0f)
	{
		return 0.0f;
	}
	const float Applied = FMath::Min(Health, Damage);
	Health -= Applied;
	if (Health == 0.0f)
	{
		SetActorEnableCollision(false);
		SetActorTickEnabled(false);
		Subject->PlayAnimation(Shutdown, false);
		StatusLight->SetVisibility(false);
		APulseImpactEffect::SpawnDestruction(*GetWorld(), GetActorLocation() + FVector(0, 0, 28), 0.95f);
		Mode->RegisterDisabledRelay();
		SetLifeSpan(1.1f);
	}
	return Applied;
}
