#include "PulseGameMode.h"

#include "PulseArena.h"
#include "PulseAssets.h"
#include "PulseBoss.h"
#include "PulseCharacter.h"
#include "PulseDrone.h"
#include "PulseHUD.h"
#include "PulseRelay.h"
#include "PulseSentry.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

APulseGameMode::APulseGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = APulseCharacter::StaticClass();
	HUDClass = APulseHUD::StaticClass();
}

void APulseGameMode::BeginPlay()
{
	Super::BeginPlay();
	StartTime = GetWorld()->GetTimeSeconds();
	EventSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Pulse/Audio/S_Unlock.S_Unlock"));
	for (TActorIterator<APulseArena> It(GetWorld()); It; ++It)
	{
		Arena = *It;
		break;
	}
	if (!Arena)
	{
		Arena = GetWorld()->SpawnActor<APulseArena>();
	}

	struct FDronePlacement
	{
		FVector Position;
		float Patrol;
		bool bArmed;
	};
	const FDronePlacement Placements[] = {
		{FVector(325, -190, 162), 0, false},
		{FVector(800, 185, 202), 120, false},
		{FVector(1640, -320, 190), 255, true},
		{FVector(2260, 470, 245), 215, true},
		{FVector(3180, 160, 211), 310, true},
		{FVector(3820, -450, 274), 230, true}
	};
	for (const FDronePlacement& Entry : Placements)
	{
		const FVector Position = Arena->GetActorTransform().TransformPosition(Entry.Position);
		if (APulseDrone* Drone = GetWorld()->SpawnActor<APulseDrone>(Position, FRotator(0, 180, 0)))
		{
			Drones.Add(Drone);
			Drone->Configure(Drones.Num(), Entry.Patrol, Entry.bArmed);
		}
	}
	HangarDroneCount = Drones.Num();
}

void APulseGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsActive() || !Arena)
	{
		return;
	}
	APulseCharacter* Player = Cast<APulseCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player)
	{
		return;
	}
	const FVector Position = Player->GetActorLocation();
	if (bSupplyReady && FVector::DistSquared(Position, Arena->GetSupplyPoint()) < FMath::Square(115.0f))
	{
		bSupplyReady = false;
		Player->AddCarbineReserve(40);
		Arena->ConsumeSupply();
		SupplyMessageUntil = GetWorld()->GetTimeSeconds() + 2.5f;
		Pulse::PlaySound(this, EventSound, Position, 0.60f, 1.18f);
	}
	const FTransform& ArenaTransform = Arena->GetActorTransform();
	const FVector LocalPosition = ArenaTransform.InverseTransformPosition(Position);
	const float Exposure = LocalPosition.X >= 8990.0 ? -0.30f : (LocalPosition.X >= 4590.0 ? 0.10f : -0.75f);
	Player->SetSectorExposure(Exposure);
	if (Mission == EPulseMission::ExitOpen && LocalPosition.X >= 4310.0 && FMath::Abs(LocalPosition.Y) < 310.0)
	{
		StartConduit(*Player);
	}
	else if (Mission == EPulseMission::ConduitOpen && LocalPosition.X >= 9180.0)
	{
		StartBoss(*Player);
	}
}

void APulseGameMode::StartConduit(APulseCharacter& Player)
{
	Mission = EPulseMission::Conduit;
	PreparePlayerForEncounter(Player, 64);
	const FTransform& Layout = Arena->GetActorTransform();
	const FVector RelayLocations[] = {FVector(5600, -870, 101), FVector(7040, 895, 101), FVector(8520, -910, 101)};
	const FVector GuardLocations[] = {FVector(6040, 325, 102), FVector(6500, 720, 102), FVector(8030, 220, 102)};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(RelayLocations); ++Index)
	{
		const FRotator Facing(0, Index == 1 ? -90.0f : 90.0f, 0);
		const FVector SubjectPosition = Layout.TransformPosition(RelayLocations[Index]);
		const FRotator SubjectFacing = Layout.TransformRotation(Facing.Quaternion()).Rotator();
		APulseRelay* Relay = GetWorld()->SpawnActor<APulseRelay>(SubjectPosition, SubjectFacing);
		if (Relay)
		{
			Relay->SetSubjectAppearance(Index);
			++RelayCount;
		}
		const FVector GuardPosition = Layout.TransformPosition(GuardLocations[Index]);
		if (APulseSentry* Guard = GetWorld()->SpawnActor<APulseSentry>(GuardPosition, FRotator(0, 180, 0)))
		{
			Guard->Guard(Index > 0 ? Relay : nullptr, Index == 1);
			Sentries.Add(Guard);
			++RemainingSentries;
		}
	}
	TryOpenConduitExit();
}

void APulseGameMode::RegisterDisabledRelay()
{
	if (Mission != EPulseMission::Conduit)
	{
		return;
	}
	++DisabledRelays;
	TryOpenConduitExit();
}

void APulseGameMode::RegisterDisabledSentry()
{
	if (Mission != EPulseMission::Conduit || RemainingSentries <= 0)
	{
		return;
	}
	--RemainingSentries;
	TryOpenConduitExit();
}

void APulseGameMode::TryOpenConduitExit()
{
	if (Mission == EPulseMission::Conduit && DisabledRelays >= RelayCount && RemainingSentries == 0)
	{
		Mission = EPulseMission::ConduitOpen;
		Arena->OpenBossGate();
		PlayGateSound();
	}
}

void APulseGameMode::StartBoss(APulseCharacter& Player)
{
	const FTransform& Layout = Arena->GetActorTransform();
	Boss = GetWorld()->SpawnActor<APulseBoss>(Layout.TransformPosition(FVector(11905, 0, 120)), FRotator(0, 180, 0));
	if (!Boss)
	{
		return;
	}
	Mission = EPulseMission::Boss;
	PreparePlayerForEncounter(Player, 96);
	Boss->StartEncounter(Player, Layout);
	Arena->SealBossGate();
}

void APulseGameMode::PreparePlayerForEncounter(APulseCharacter& Player, int32 MinimumReserve)
{
	for (TActorIterator<APulseBolt> Bolt(GetWorld()); Bolt; ++Bolt)
	{
		Bolt->Destroy();
	}
	Player.PrepareForEncounter(MinimumReserve);
}

void APulseGameMode::PlayGateSound() const
{
	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		Pulse::PlaySound(this, EventSound, Player->GetActorLocation(), 0.68f);
	}
}

void APulseGameMode::RegisterDisabledDrone()
{
	if (Mission != EPulseMission::Active)
	{
		return;
	}

	++DisabledDrones;
	if (DisabledDrones == HangarDroneCount)
	{
		Mission = EPulseMission::ExitOpen;
		Arena->OpenExit();
		PlayGateSound();
	}
}

void APulseGameMode::FinishMission(bool bSuccess, float ResultDelay)
{
	if (!IsActive())
	{
		return;
	}
	FinalTime = GetElapsed();
	ResultVisibleAt = GetWorld()->GetTimeSeconds() + ResultDelay;
	Mission = bSuccess ? EPulseMission::Complete : EPulseMission::Failed;
	if (APulseCharacter* Player = Cast<APulseCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Player->EndMission();
		Pulse::PlaySound(this, EventSound, Player->GetActorLocation(), 0.65f, bSuccess ? 1.1f : 0.60f);
	}
}

bool APulseGameMode::ShouldShowResult() const
{
	return !IsActive() && GetWorld()->GetTimeSeconds() >= ResultVisibleAt;
}

void APulseGameMode::RestartMission()
{
	if (bRestartRequested)
	{
		return;
	}
	bRestartRequested = true;
	const FString Map = UGameplayStatics::GetCurrentLevelName(this, true);
	UGameplayStatics::OpenLevel(this, FName(*Map));
}

float APulseGameMode::GetElapsed() const
{
	return IsActive() ? GetWorld()->GetTimeSeconds() - StartTime : FinalTime;
}

float APulseGameMode::GetSupplyMessageTime() const
{
	return FMath::Max(0.0f, SupplyMessageUntil - GetWorld()->GetTimeSeconds());
}

FVector APulseGameMode::GetExitPoint() const
{
	return Arena ? Arena->GetExitPoint() : FVector::ZeroVector;
}

FVector APulseGameMode::GetBossGatePoint() const
{
	return Arena ? Arena->GetBossGatePoint() : FVector::ZeroVector;
}
