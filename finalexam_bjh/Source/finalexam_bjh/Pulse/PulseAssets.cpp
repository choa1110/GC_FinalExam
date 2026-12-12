#include "PulseAssets.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"

UStaticMesh* Pulse::Cube()
{
	return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
}

UStaticMesh* Pulse::Sphere()
{
	return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
}

UStaticMesh* Pulse::Cylinder()
{
	return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
}

UStaticMesh* Pulse::Panel()
{
	return LoadObject<UStaticMesh>(nullptr,
		TEXT("/Game/LevelPrototyping/Meshes/SM_ChamferCube.SM_ChamferCube"));
}

UMaterialInterface* Pulse::Surface()
{
	return LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Pulse/Materials/M_PulseSurface.M_PulseSurface"));
}

UMaterialInterface* Pulse::Emissive()
{
	return LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Pulse/Materials/M_PulseLight.M_PulseLight"));
}

UMaterialInstanceDynamic* Pulse::MakeMaterial(UObject* Owner, UMaterialInterface* Base,
	const FLinearColor& Color, float Strength, float Metallic)
{
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(
		Base ? Base : UMaterial::GetDefaultMaterial(MD_Surface), Owner);
	Material->SetVectorParameterValue(TEXT("Tint"), Color);
	Material->SetScalarParameterValue(TEXT("Strength"), Strength);
	Material->SetScalarParameterValue(TEXT("Metallic"), Metallic);
	return Material;
}

void Pulse::PlaySound(const UObject* Context, USoundBase* Sound, const FVector& Location,
	float Volume, float Pitch)
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(Context, Sound, Location, Volume, Pitch);
	}
}

void Pulse::ShowBeam(UWorld& World, const FVector& Start, const FVector& End,
	const FLinearColor& Color, float Radius, float Duration)
{
	const FVector Delta = End - Start;
	if (Delta.IsNearlyZero())
	{
		return;
	}

	AStaticMeshActor* Beam = World.SpawnActor<AStaticMeshActor>(
		AStaticMeshActor::StaticClass(), (Start + End) * 0.5, FRotationMatrix::MakeFromZ(Delta).Rotator());
	if (!Beam)
	{
		return;
	}

	UStaticMeshComponent* Mesh = Beam->GetStaticMeshComponent();
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(Cylinder());
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetMaterial(0, MakeMaterial(Beam, Emissive(), Color, 7.0f));
	Beam->SetActorScale3D(FVector(Radius / 50.0f, Radius / 50.0f, Delta.Size() / 100.0f));
	Beam->SetLifeSpan(Duration);
}
