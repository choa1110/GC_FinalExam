#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "PulseGameMode.generated.h"

class APulseArena;
class APulseBoss;
class APulseDrone;
class APulseRelay;
class APulseSentry;
class USoundBase;

enum class EPulseMission : uint8 { Active, ExitOpen, Conduit, ConduitOpen, Boss, Complete, Failed };

UCLASS()
class APulseGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	APulseGameMode();
	virtual void Tick(float DeltaSeconds) override;
	void RegisterDisabledDrone();
	void RegisterDisabledRelay();
	void RegisterDisabledSentry();
	void FinishMission(bool bSuccess, float ResultDelay = 0.0f);
	void RestartMission();
	bool IsActive() const { return Mission != EPulseMission::Complete && Mission != EPulseMission::Failed; }
	bool ShouldShowResult() const;
	EPulseMission GetMission() const { return Mission; }
	int32 GetDisabledDrones() const { return DisabledDrones; }
	int32 GetTotalDrones() const { return HangarDroneCount; }
	int32 GetDisabledRelays() const { return DisabledRelays; }
	int32 GetTotalRelays() const { return RelayCount; }
	int32 GetRemainingSentries() const { return RemainingSentries; }
	const APulseBoss* GetBoss() const { return Boss; }
	float GetElapsed() const;
	float GetSupplyMessageTime() const;
	const TArray<TObjectPtr<APulseDrone>>& GetDrones() const { return Drones; }
	const TArray<TWeakObjectPtr<APulseSentry>>& GetSentries() const { return Sentries; }
	FVector GetExitPoint() const;
	FVector GetBossGatePoint() const;

protected:
	virtual void BeginPlay() override;

private:
	void StartConduit(class APulseCharacter& Player);
	void StartBoss(class APulseCharacter& Player);
	void TryOpenConduitExit();
	void PreparePlayerForEncounter(APulseCharacter& Player, int32 MinimumReserve);
	void PlayGateSound() const;

	UPROPERTY()
	TObjectPtr<APulseArena> Arena;
	UPROPERTY()
	TArray<TObjectPtr<APulseDrone>> Drones;
	TArray<TWeakObjectPtr<APulseSentry>> Sentries;
	UPROPERTY()
	TObjectPtr<APulseBoss> Boss;
	UPROPERTY()
	TObjectPtr<USoundBase> EventSound;
	EPulseMission Mission = EPulseMission::Active;
	int32 DisabledDrones = 0;
	int32 HangarDroneCount = 0;
	int32 DisabledRelays = 0;
	int32 RelayCount = 0;
	int32 RemainingSentries = 0;
	float StartTime = 0.0f;
	float FinalTime = 0.0f;
	float ResultVisibleAt = 0.0f;
	float SupplyMessageUntil = 0.0f;
	bool bSupplyReady = true;
	bool bRestartRequested = false;
};
