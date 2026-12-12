#include "PulseDrone.h"

#include "PulseAssets.h"
#include "PulseCharacter.h"
#include "PulseGameMode.h"
#include "PulseImpactEffect.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

namespace
{
	const FLinearColor Amber(1.0f, 0.28f, 0.035f);
	const FLinearColor Warning(1.0f, 0.035f, 0.015f);
}

APulseDrone::APulseDrone()
{
	Tags.Add(Pulse::DamageableTag);
	PrimaryActorTick.bCanEverTick = true;
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("HitVolume"));
	SetRootComponent(Collision);
	Collision->SetSphereRadius(53.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	Shell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Chassis"));
	Shell->SetupAttachment(Collision);
	Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	UStaticMesh* Imported = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Pulse/Models/SM_PulseDrone.SM_PulseDrone"));
	Shell->SetStaticMesh(Imported ? Imported : Pulse::Sphere());
	if (!Imported)
	{
		Shell->SetRelativeScale3D(FVector(0.82, 1.02, 0.58));
	}

	const auto Part = [this](const TCHAR* Name, UStaticMesh* Shape, FVector P, FVector S, FRotator R)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Collision);
		Mesh->SetStaticMesh(Shape);
		Mesh->SetRelativeLocationAndRotation(P, R);
		Mesh->SetRelativeScale3D(S);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		return Mesh;
	};
	Core = Part(TEXT("Optic"), Pulse::Sphere(), FVector(35, 0, 0), FVector(0.26, 0.45, 0.32), FRotator::ZeroRotator);
	Details.Add(Part(TEXT("OpticRim"), Pulse::Cylinder(), FVector(31, 0, 0), FVector(0.56, 0.56, 0.12), FRotator(90, 0, 0)));
	Details.Add(Part(TEXT("WingLeft"), Pulse::Cube(), FVector(-4, -48, 0), FVector(0.55, 0.26, 0.15), FRotator(0, -12, 0)));
	Details.Add(Part(TEXT("WingRight"), Pulse::Cube(), FVector(-4, 48, 0), FVector(0.55, 0.26, 0.15), FRotator(0, 12, 0)));
	Details.Add(Part(TEXT("PilotLeft"), Pulse::Cube(), FVector(15, -56, 0), FVector(0.15, 0.12, 0.06), FRotator::ZeroRotator));
	Details.Add(Part(TEXT("PilotRight"), Pulse::Cube(), FVector(15, 56, 0), FVector(0.15, 0.12, 0.06), FRotator::ZeroRotator));

	CoreLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CoreLight"));
	CoreLight->SetupAttachment(Core);
	CoreLight->SetLightColor(FColor(255, 107, 27));
	CoreLight->SetAttenuationRadius(205);
	CoreLight->SetCastShadows(false);
}

void APulseDrone::BeginPlay()
{
	Super::BeginPlay();
	Origin = GetActorLocation();
	CoreMaterial = Pulse::MakeMaterial(this, Pulse::Emissive(), Amber, 4.0f);
	Core->SetMaterial(0, CoreMaterial);
	Shell->SetMaterial(0, Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.18f, 0.22f, 0.27f), 1, 0.66f));
	UMaterialInstanceDynamic* DetailsMaterial = Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.045f, 0.065f, 0.085f), 1, 0.46f);
	for (int32 Index = 0; Index < Details.Num(); ++Index)
	{
		Details[Index]->SetMaterial(0, Index < 3 ? DetailsMaterial : CoreMaterial.Get());
	}
	ChargeSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Pulse/Audio/S_DroneCharge.S_DroneCharge"));
	DisableSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Pulse/Audio/S_DroneDown.S_DroneDown"));
}

void APulseDrone::Configure(int32 InNumber, float InPatrolWidth, bool bInArmed)
{
	Number = InNumber;
	PatrolWidth = InPatrolWidth;
	bArmed = bInArmed;
	MaxHealth = Number < 3 ? 68.0f : (Number < 5 ? 88.0f : 100.0f);
	Health = MaxHealth;
	NextPulse = 3.0f + 0.65f * Number;
}

void APulseDrone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (!IsActive())
	{
		AddActorWorldOffset(FVector(0, 0, -180.0f * DeltaSeconds));
		AddActorLocalRotation(FRotator(50.0f, 0, 125.0f) * DeltaSeconds);
		SetActorScale3D(FVector(FMath::Max(0.05f, GetActorScale3D().X - 1.9f * DeltaSeconds)));
		return;
	}

	const FVector Goal = Origin + FVector(0, FMath::Sin(Age * 1.2f + Number * 0.8f) * PatrolWidth,
		FMath::Sin(Age * 2.4f + Number) * 24.0f);
	SetActorLocation(Goal);

	const APulseCharacter* Player = Cast<APulseCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player || Player->IsDefeated())
	{
		return;
	}
	const FVector Target = Player->GetActorLocation() + FVector(0, 0, 32);
	const FVector Look = bCharging ? LockedTarget - Goal : Target - Goal;
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Look.Rotation(), DeltaSeconds, 8.0f));
	HitFlash = FMath::Max(0.0f, HitFlash - DeltaSeconds * 6.5f);
	UpdateCore((bCharging ? 7.0f + FMath::Sin(Age * 28.0f) * 3.5f : 4.0f) + HitFlash * 8.0f,
		bCharging ? Warning : Amber);

	if (!bArmed || FVector::DistSquared(Goal, Target) > FMath::Square(2000.0f))
	{
		bCharging = false;
		return;
	}
	const APulseGameMode* Mode = GetWorld()->GetAuthGameMode<APulseGameMode>();
	if (!Mode || !Mode->IsActive())
	{
		bCharging = false;
		return;
	}

	if (bCharging && Age >= ChargeTime)
	{
		Fire((LockedTarget - Core->GetComponentLocation()).GetSafeNormal());
		NextPulse = Age + 3.1f + Number * 0.12f;
		bCharging = false;
	}
	else if (!bCharging && Age >= NextPulse)
	{
		FCollisionQueryParams Query(SCENE_QUERY_STAT(PulseDroneSight), false, this);
		FHitResult Hit;
		GetWorld()->LineTraceSingleByChannel(Hit, Core->GetComponentLocation(), Target, ECC_Visibility, Query);
		if (!Hit.bBlockingHit || Hit.GetActor() == Player)
		{
			LockedTarget = Target;
			ChargeTime = Age + 0.78f;
			bCharging = true;
			Pulse::PlaySound(this, ChargeSound, Goal, 0.52f);
		}
		else
		{
			NextPulse = Age + 0.42f;
		}
	}
}

void APulseDrone::Fire(const FVector& Direction)
{
	FActorSpawnParameters Params;
	Params.Owner = this;
	if (APulseBolt* Bolt = GetWorld()->SpawnActor<APulseBolt>(
		Core->GetComponentLocation() + Direction * 18, Direction.Rotation(), Params))
	{
		Bolt->Launch(Direction);
	}
}

float APulseDrone::TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer)
{
	if (!IsActive() || Damage <= 0.0f)
	{
		return 0.0f;
	}
	const float Applied = FMath::Min(Damage, Health);
	Health -= Applied;
	HitFlash = 1.0f;
	if (!IsActive())
	{
		DisableDrone();
	}
	return Applied;
}

void APulseDrone::DisableDrone()
{
	SetActorEnableCollision(false);
	UpdateCore(13.0f, FLinearColor(0.20f, 0.8f, 1.0f));
	Pulse::PlaySound(this, DisableSound, GetActorLocation(), 0.63f);
	APulseImpactEffect::SpawnDestruction(*GetWorld(), GetActorLocation());

	if (APulseGameMode* Mode = GetWorld()->GetAuthGameMode<APulseGameMode>())
	{
		Mode->RegisterDisabledDrone();
	}
	SetLifeSpan(0.49f);
}

void APulseDrone::UpdateCore(float Strength, const FLinearColor& Tint)
{
	if (CoreMaterial)
	{
		CoreMaterial->SetVectorParameterValue(TEXT("Tint"), Tint);
		CoreMaterial->SetScalarParameterValue(TEXT("Strength"), Strength);
	}
	CoreLight->SetIntensity(60.0f * Strength);
	CoreLight->SetLightColor(Tint);
}

FVector APulseDrone::GetHudAnchor() const { return GetActorLocation() + FVector(0, 0, 66); }

APulseBolt::APulseBolt()
{
	PrimaryActorTick.bCanEverTick = true;
	InitialLifeSpan = 3.0f;
	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Pulse"));
	SetRootComponent(Visual);
	const auto Layer = [this](const TCHAR* Name, FVector Position, FVector Scale)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Visual);
		Mesh->SetStaticMesh(Pulse::Sphere());
		Mesh->SetRelativeLocation(Position);
		Mesh->SetRelativeScale3D(Scale);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		return Mesh;
	};
	HotCore = Layer(TEXT("WhiteHotCore"), FVector(6, 0, 0), FVector(0.27, 0.087, 0.087));
	Trail = Layer(TEXT("EnergyTail"), FVector(-42, 0, 0), FVector(1.13, 0.072, 0.072));
	Wake = Layer(TEXT("EnergyWake"), FVector(-92, 0, 0), FVector(1.12, 0.029, 0.029));
}

void APulseBolt::Launch(const FVector& Direction, float Speed, float Damage, FLinearColor Tint)
{
	Velocity = Direction * Speed;
	HitDamage = Damage;
	HotCore->SetMaterial(0, Pulse::MakeMaterial(this, Pulse::Emissive(), FMath::Lerp(Tint, FLinearColor::White, 0.66f), 13.0f));
	Trail->SetMaterial(0, Pulse::MakeMaterial(this, Pulse::Emissive(), Tint, 8.0f));
	Wake->SetMaterial(0, Pulse::MakeMaterial(this, Pulse::Emissive(), Tint, 2.2f));
}

void APulseBolt::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FVector Start = GetActorLocation();
	const FVector End = Start + Velocity * DeltaSeconds;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(PulseBolt), false, this);
	Query.AddIgnoredActor(GetOwner());
	FCollisionObjectQueryParams Mask;
	Mask.AddObjectTypesToQuery(ECC_WorldStatic);
	Mask.AddObjectTypesToQuery(ECC_Pawn);
	FHitResult Hit;
	if (GetWorld()->SweepSingleByObjectType(Hit, Start, End, FQuat::Identity,
		Mask, FCollisionShape::MakeSphere(9.0f), Query))
	{
		if (APulseCharacter* Player = Cast<APulseCharacter>(Hit.GetActor()))
		{
			UGameplayStatics::ApplyDamage(Player, HitDamage, nullptr, GetOwner(), nullptr);
		}
		APulseImpactEffect::SpawnHit(*GetWorld(), Hit);
		Destroy();
		return;
	}
	SetActorLocation(End);
}
