#include "PulseImpactEffect.h"

#include "PulseAssets.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

APulseImpactEffect::APulseImpactEffect()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = false;

	Streaks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Sparks"));
	SetRootComponent(Streaks);
	Streaks->SetMobility(EComponentMobility::Movable);
	Streaks->SetStaticMesh(Pulse::Cylinder());
	Streaks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Streaks->SetCanEverAffectNavigation(false);
	Streaks->SetCastShadow(false);
	Streaks->SetReceivesDecals(false);

	Flash = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flash"));
	Flash->SetupAttachment(Streaks);
	Flash->SetMobility(EComponentMobility::Movable);
	Flash->SetStaticMesh(Pulse::Sphere());
	Flash->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flash->SetCanEverAffectNavigation(false);
	Flash->SetCastShadow(false);
	Flash->SetReceivesDecals(false);
}

void APulseImpactEffect::SpawnHit(UWorld& World, const FHitResult& Hit)
{
	const FVector Normal = Hit.ImpactNormal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	if (APulseImpactEffect* Effect = World.SpawnActor<APulseImpactEffect>(
		Hit.ImpactPoint + Normal * 5.0f, FRotator::ZeroRotator))
	{
		Effect->Start(Normal, false, 1.0f);
	}
}

void APulseImpactEffect::SpawnDestruction(UWorld& World, const FVector& Location, float Scale)
{
	if (APulseImpactEffect* Effect = World.SpawnActor<APulseImpactEffect>(Location, FRotator::ZeroRotator))
	{
		Effect->Start(FVector::UpVector, true, Scale);
	}
}

void APulseImpactEffect::Start(const FVector& Normal, bool bDestruction, float Scale)
{
	const int32 SparkCount = bDestruction ? 20 : 6;
	Duration = bDestruction ? FMath::Min(0.88f, 0.58f * FMath::Sqrt(Scale)) : 0.19f;
	FlashSize = (bDestruction ? 0.96f : 0.16f) * Scale;
	FallAcceleration = bDestruction ? 490.0f : 310.0f;

	const FLinearColor SparkColor = bDestruction ? FLinearColor(1.0f, 0.24f, 0.034f) : FLinearColor(1.0f, 0.61f, 0.16f);
	const FLinearColor FlashColor = bDestruction ? FLinearColor(0.37f, 0.88f, 1.0f) : FLinearColor(1.0f, 0.83f, 0.50f);
	SparkMaterial = Pulse::MakeMaterial(this, Pulse::Emissive(), SparkColor, 8.0f);
	FlashMaterial = Pulse::MakeMaterial(this, Pulse::Emissive(), FlashColor, 8.0f);
	Streaks->SetMaterial(0, SparkMaterial);
	Flash->SetMaterial(0, FlashMaterial);

	Sparks.Reserve(SparkCount);
	SparkTransforms.SetNum(SparkCount);
	for (int32 Index = 0; Index < SparkCount; ++Index)
	{
		const FVector Direction = bDestruction ? FMath::VRand() : FMath::VRandCone(Normal, FMath::DegreesToRadians(70.0f));
		const float Speed = bDestruction ? FMath::FRandRange(260.0f, 540.0f) : FMath::FRandRange(135.0f, 365.0f);
		const float Width = (bDestruction ? 0.025f : 0.014f) * FMath::FRandRange(0.8f, 1.45f) * Scale;
		const float Length = (bDestruction ? 0.23f : 0.15f) * FMath::FRandRange(0.6f, 1.45f) * Scale;
		Sparks.Add({Direction * Speed * Scale, Width, Length});
	}
	UpdateVisuals();
	Streaks->AddInstances(SparkTransforms, false, false, false);
	SetActorTickEnabled(true);
	SetLifeSpan(Duration);
}

void APulseImpactEffect::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	UpdateVisuals();
	Streaks->BatchUpdateInstancesTransforms(0, SparkTransforms, false, true);
}

void APulseImpactEffect::UpdateVisuals()
{
	const float Life = FMath::Clamp(Age / Duration, 0.0f, 1.0f);
	const float Fade = 1.0f - Life;
	for (int32 Index = 0; Index < Sparks.Num(); ++Index)
	{
		const FSpark& Spark = Sparks[Index];
		const FVector Position = Spark.Velocity * (Age + 0.02f) - FVector::UpVector * (0.5f * FallAcceleration * Age * Age);
		const FVector Velocity = Spark.Velocity - FVector::UpVector * (FallAcceleration * Age);
		const FQuat Rotation = FRotationMatrix::MakeFromZ(Velocity.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector)).ToQuat();
		SparkTransforms[Index] = FTransform(Rotation, Position,
			FVector(Spark.Width, Spark.Width, Spark.Length) * FMath::Max(0.01f, Fade));
	}
	SparkMaterial->SetScalarParameterValue(TEXT("Strength"), 8.0f * Fade);

	const float FlashFade = FMath::Clamp(1.0f - Life * 2.8f, 0.0f, 1.0f);
	Flash->SetVisibility(FlashFade > 0.0f);
	Flash->SetRelativeScale3D(FVector(FlashSize * FMath::Max(0.01f, FlashFade)));
	FlashMaterial->SetScalarParameterValue(TEXT("Strength"), 13.0f * FlashFade);
}
