#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class USoundBase;
class UStaticMesh;

namespace Pulse
{
	inline const FName DamageableTag(TEXT("PulseDamageable"));
	inline const FName ReinforcementBoltTag(TEXT("PulseReinforcementBolt"));
	UStaticMesh* Cube();
	UStaticMesh* Sphere();
	UStaticMesh* Cylinder();
	UStaticMesh* Panel();
	UMaterialInterface* Surface();
	UMaterialInterface* Emissive();
	UMaterialInstanceDynamic* MakeMaterial(UObject* Owner, UMaterialInterface* Base,
		const FLinearColor& Color, float Strength = 1.0f, float Metallic = 0.15f);
	void PlaySound(const UObject* Context, USoundBase* Sound, const FVector& Location,
		float Volume = 1.0f, float Pitch = 1.0f);
	void ShowBeam(UWorld& World, const FVector& Start, const FVector& End,
		const FLinearColor& Color, float Radius = 1.5f, float Duration = 0.08f);
}
