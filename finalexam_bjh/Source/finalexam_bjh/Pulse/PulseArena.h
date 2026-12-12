#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PulseArena.generated.h"

class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS()
class APulseArena : public AActor
{
	GENERATED_BODY()

public:
	APulseArena();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	void OpenExit();
	void OpenBossGate();
	void SealBossGate();
	void ConsumeSupply();
	FVector GetExitPoint() const;
	FVector GetSupplyPoint() const;
	FVector GetBossGatePoint() const;

private:
	enum class EFinish : uint8 { Dark, Steel, Floor, Teal, Amber, Exit, White, Violet, Count };
	UStaticMeshComponent* Part(UStaticMesh* Shape, FVector P, FVector S, EFinish Style,
		bool bSolid = true, FRotator R = FRotator::ZeroRotator);
	void Sign(const TCHAR* Text, FVector P, FRotator R, float Size, FColor Color);
	void Light(FVector P, FColor Color, float Intensity, float Radius, bool bShadow = false);
	void Cover(FVector P, FVector Size);
	void ApplyFinishes();
	void AddCombatFillLights();
	void AddLabDressing();

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
	TArray<EFinish> Finishes;
	int32 SignCount = 0;
	int32 LightCount = 0;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> SupplyPieces;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ExitMaterial;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ExitDoor;
	UPROPERTY()
	TObjectPtr<UTextRenderComponent> ExitSign;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> BossGate;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CoreBarrier;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> BossGateLights;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BossGateLightMaterial;
};
