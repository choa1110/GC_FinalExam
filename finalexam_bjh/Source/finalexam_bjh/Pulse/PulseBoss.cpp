#include "PulseBoss.h"

#include "PulseAssets.h"
#include "PulseCharacter.h"
#include "PulseDrone.h"
#include "PulseGameMode.h"
#include "PulseImpactEffect.h"
#include "PulseSentry.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

namespace
{
	const FLinearColor Warning(1.0f, 0.14f, 0.035f);
	const FLinearColor Sweep(1.0f, 0.46f, 0.035f);
	const FLinearColor Exposed(0.04f, 0.86f, 1.0f);
	const FLinearColor Violet(0.52f, 0.085f, 1.0f);
	const FLinearColor LaserWarning(1.0f, 0.095f, 0.35f);
	const FLinearColor LaserFlash(1.0f, 0.62f, 0.82f);
}

APulseBoss::APulseBoss()
{
	Tags.Add(Pulse::DamageableTag);
	PrimaryActorTick.bCanEverTick = true;
	Chassis = CreateDefaultSubobject<USceneComponent>(TEXT("Chassis"));
	SetRootComponent(Chassis);

	const auto Part = [this](const TCHAR* Name, UStaticMesh* Shape, FVector Position, FVector Scale)
	{
		UStaticMeshComponent* Piece = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Piece->SetupAttachment(Chassis);
		Piece->SetStaticMesh(Shape);
		Piece->SetRelativeLocation(Position);
		Piece->SetRelativeScale3D(Scale);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCastShadow(false);
		return Piece;
	};
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WardenModel"));
	Body->SetupAttachment(Chassis);
	Body->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple")));
	Body->SetRelativeRotation(FRotator(0, -90, 0));
	Body->SetRelativeScale3D(FVector(2.17));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCastShadow(false);

	ArmorTarget = CreateDefaultSubobject<UCapsuleComponent>(TEXT("ArmorTarget"));
	ArmorTarget->SetupAttachment(Chassis);
	ArmorTarget->SetRelativeLocation(FVector(0, 0, 204));
	ArmorTarget->InitCapsuleSize(67.0f, 188.0f);
	ArmorTarget->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ArmorTarget->SetCollisionResponseToAllChannels(ECR_Ignore);
	ArmorTarget->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	UStaticMesh* Plate = Pulse::Panel();
	if (!Plate)
	{
		Plate = Pulse::Cube();
	}
	const auto Shell = [&Part, Plate](const TCHAR* Name, FVector Location, FVector Scale, FRotator Rotation)
	{
		UStaticMeshComponent* Piece = Part(Name, Plate, Location, Scale);
		Piece->SetRelativeRotation(Rotation);
		return Piece;
	};
	for (int32 Wing = 0; Wing < 2; ++Wing)
	{
		const float Side = Wing == 0 ? -1.0f : 1.0f;
		Armor.Add(Shell(*FString::Printf(TEXT("Pauldron_%d"), Wing),
			FVector(6, Side * 75, 303), FVector(0.74, 0.49, 0.57), FRotator(-13, Side * 16, Side * 19)));
		Armor.Add(Shell(*FString::Printf(TEXT("WingArmor_%d"), Wing),
			FVector(-36, Side * 116, 285), FVector(0.61, 0.31, 1.65), FRotator(-15, Side * 11, Side * 30)));
		AlloyTrim.Add(Shell(*FString::Printf(TEXT("WingTrim_%d"), Wing),
			FVector(-5, Side * 130, 301), FVector(0.17, 0.12, 1.18), FRotator(-15, Side * 11, Side * 30)));
		Indicators.Add(Part(*FString::Printf(TEXT("ShoulderLight_%d"), Wing),
			Pulse::Cube(), FVector(43, Side * 75, 316), FVector(0.028, 0.26, 0.065)));
		Shutters.Add(Shell(*FString::Printf(TEXT("CoreShutter_%d"), Wing),
			FVector(102, Side * 24, 273), FVector(0.21, 0.48, 0.86), FRotator::ZeroRotator));
	}
	Armor.Add(Shell(TEXT("CoreHousing"), FVector(47, 0, 273), FVector(0.65, 1.38, 1.15), FRotator::ZeroRotator));
	Armor.Add(Shell(TEXT("HelmetCrest"), FVector(5, 0, 369), FVector(0.55, 0.53, 0.32), FRotator(-8, 0, 0)));
	AlloyTrim.Add(Shell(TEXT("HelmetJaw"), FVector(22, 0, 344), FVector(0.47, 0.50, 0.18), FRotator(8, 0, 0)));
	Indicators.Add(Part(TEXT("HelmetVisor"), Pulse::Cube(), FVector(33, 0, 365), FVector(0.06, 0.53, 0.066)));

	for (int32 Segment = 0; Segment < 12; ++Segment)
	{
		const float Angle = 2.0f * UE_PI * Segment / 12.0f;
		UStaticMeshComponent* Coil = Part(*FString::Printf(TEXT("CollarCoil_%d"), Segment), Pulse::Cube(),
			FVector(89, 56 * FMath::Cos(Angle), 273 + 56 * FMath::Sin(Angle)), FVector(0.055, 0.073, 0.205));
		Coil->SetRelativeRotation(FRotationMatrix::MakeFromZ(FVector(0, -FMath::Sin(Angle), FMath::Cos(Angle))).Rotator());
		Indicators.Add(Coil);
	}
	Core = Part(TEXT("Emitter"), Pulse::Sphere(), FVector(84, 0, 273), FVector(0.48, 0.71, 0.71));
	CoreTarget = CreateDefaultSubobject<USphereComponent>(TEXT("CoreTarget"));
	CoreTarget->SetupAttachment(Chassis);
	CoreTarget->SetRelativeLocation(FVector(88, 0, 273));
	CoreTarget->SetSphereRadius(50.0f);
	CoreTarget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoreTarget->SetCollisionResponseToAllChannels(ECR_Ignore);
	CoreTarget->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	Hazard = Part(TEXT("FloorHazard"), Pulse::Cube(), FVector::ZeroVector, FVector::OneVector);
	Hazard->SetAbsolute(true, true, true);
	Hazard->SetVisibility(false);
	BurstZone = Part(TEXT("BurstZone"), Pulse::Cylinder(), FVector::ZeroVector, FVector::OneVector);
	BurstZone->SetAbsolute(true, true, true);
	BurstZone->SetVisibility(false);
	LaserColumn = Part(TEXT("CeilingLaser"), Pulse::Cylinder(), FVector::ZeroVector, FVector::OneVector);
	LaserColumn->SetAbsolute(true, true, true);
	LaserColumn->SetVisibility(false);
}

void APulseBoss::BeginPlay()
{
	Super::BeginPlay();
	Body->SetMaterial(0, Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.095f, 0.050f, 0.16f), 1.0f, 0.32f));
	UMaterialInstanceDynamic* ArmorMaterial = Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.095f, 0.13f, 0.21f), 1.0f, 0.52f);
	TrimMaterial = Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.38f, 0.27f, 0.14f), 1.0f, 0.71f);
	for (UStaticMeshComponent* Piece : Armor)
	{
		Piece->SetMaterial(0, ArmorMaterial);
	}
	for (UStaticMeshComponent* Piece : AlloyTrim)
	{
		Piece->SetMaterial(0, TrimMaterial);
	}
	for (UStaticMeshComponent* Piece : Shutters)
	{
		Piece->SetMaterial(0, TrimMaterial);
	}
	IndicatorMaterial = Pulse::MakeMaterial(this, Pulse::Emissive(), Warning, 2.6f);
	for (UStaticMeshComponent* Piece : Indicators)
	{
		Piece->SetMaterial(0, IndicatorMaterial);
	}
	CoreMaterial = Pulse::MakeMaterial(this, Pulse::Emissive(), Warning, 2.0f);
	HazardMaterial = Pulse::MakeMaterial(this, Pulse::Emissive(), Warning, 1.0f);
	Core->SetMaterial(0, CoreMaterial);
	Hazard->SetMaterial(0, HazardMaterial);
	BurstZone->SetMaterial(0, HazardMaterial);
	LaserMaterial = Pulse::MakeMaterial(this, Pulse::Emissive(), LaserFlash, 7.5f);
	LaserColumn->SetMaterial(0, LaserMaterial);
	GuardPose = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Characters/Mannequins/Anims/Rifle/MF_Rifle_Idle_ADS.MF_Rifle_Idle_ADS"));
	AttackPose = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack"));
	StrafeLeftPose = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Characters/Mannequins/Anims/Rifle/Jog/MF_Rifle_Jog_Left.MF_Rifle_Jog_Left"));
	StrafeRightPose = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Characters/Mannequins/Anims/Rifle/Jog/MF_Rifle_Jog_Right.MF_Rifle_Jog_Right"));
	DeathPose = LoadObject<UAnimSequence>(nullptr,
		TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Back_01.MM_Death_Back_01"));
	ChargeSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Pulse/Audio/S_DroneCharge.S_DroneCharge"));
	ImpactSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Pulse/Audio/S_DroneDown.S_DroneDown"));
}

void APulseBoss::StartEncounter(const APulseCharacter& Player, const FTransform& Layout)
{
	SectorTransform = Layout;
	LocalOrigin = Layout.InverseTransformPosition(GetActorLocation());
	StartAttack(Player);
}

void APulseBoss::ShowHazard(FVector Position, FVector Scale, FLinearColor Color, float Strength)
{
	Hazard->SetWorldTransform(FTransform(FQuat::Identity, Position, Scale) * SectorTransform);
	HazardMaterial->SetVectorParameterValue(TEXT("Tint"), Color);
	HazardMaterial->SetScalarParameterValue(TEXT("Strength"), Strength);
	Hazard->SetVisibility(true);
}

void APulseBoss::StartAttack(const APulseCharacter& Player)
{
	const bool bOverclocked = IsOverclocked();
	CoreMaterial->SetVectorParameterValue(TEXT("Tint"), Warning);
	CoreMaterial->SetScalarParameterValue(TEXT("Strength"), bOverclocked ? 5.0f : 2.1f);
	CoreTarget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	IndicatorMaterial->SetVectorParameterValue(TEXT("Tint"), bOverclocked ? Warning : Violet);
	const FVector LocalPlayer = SectorTransform.InverseTransformPosition(Player.GetActorLocation());
	LockedY = LocalPlayer.Y;
	const EPulseBossState PhaseOne[] = {EPulseBossState::LaneWarning, EPulseBossState::SweepWarning, EPulseBossState::BurstWarning};
	const EPulseBossState PhaseTwo[] = {EPulseBossState::LaserWarning, EPulseBossState::SummonWarning,
		EPulseBossState::SweepWarning, EPulseBossState::BurstWarning, EPulseBossState::LaneWarning};
	const TConstArrayView<EPulseBossState> Patterns = bOverclocked ? MakeArrayView(PhaseTwo) : MakeArrayView(PhaseOne);
	State = Patterns[NextPattern];
	NextPattern = (NextPattern + 1) % Patterns.Num();
	AttackPassesRemaining = bOverclocked ? 2 : 1;
	bMoveRight = !bMoveRight;
	SideTarget = (bMoveRight ? 1.0f : -1.0f) * (bOverclocked ? 625.0f : 460.0f);
	TimeLeft = bOverclocked ? 0.91f : 1.24f;
	Body->PlayAnimation(bMoveRight ? StrafeLeftPose : StrafeRightPose, true);
	if (State == EPulseBossState::BurstWarning)
	{
		WarnBurst(LocalPlayer, TimeLeft + 0.34f);
	}
	else if (State == EPulseBossState::SweepWarning)
	{
		WarnSweep(TimeLeft);
	}
	else if (State == EPulseBossState::LaserWarning)
	{
		AttackPassesRemaining = 3;
		WarnLaser(LocalPlayer, 0.98f);
	}
	else if (State == EPulseBossState::SummonWarning)
	{
		TimeLeft = 1.15f;
		SummonX = LocalPlayer.X < 10370.0f ? 11050.0f : 9650.0f;
		for (float Y : {-720.0f, 720.0f})
		{
			const FVector GateBase = SectorTransform.TransformPosition(FVector(SummonX, Y, 10));
			const FVector GateTop = SectorTransform.TransformPosition(FVector(SummonX, Y, 150));
			Pulse::ShowBeam(*GetWorld(), GateBase, GateTop, Violet, 18.0f, TimeLeft);
		}
	}
	else
	{
		ShowHazard(FVector((FloorStart + FloorEnd) * 0.5f, LockedY, 1.8),
			FVector((FloorEnd - FloorStart) / 100.0f, LaneHalfWidth * 0.02f, 0.023), Warning, 1.6f);
	}
	Pulse::PlaySound(this, ChargeSound, Player.GetActorLocation(), 0.72f, bOverclocked ? 1.32f : 0.88f);
}

void APulseBoss::WarnSweep(float Delay)
{
	State = EPulseBossState::SweepWarning;
	TimeLeft = Delay;
	ShowHazard(FVector(FloorEnd, 0, 2), FVector(0.64, 27.2, 0.026), Sweep, 3.7f);
}

void APulseBoss::WarnBurst(const FVector& LocalTarget, float Delay)
{
	State = EPulseBossState::BurstWarning;
	TimeLeft = Delay;
	BurstCenter = FVector(LocalTarget.X, LocalTarget.Y, 2.0);
	const float Diameter = BurstRadius * 0.02f;
	BurstZone->SetWorldTransform(FTransform(FQuat::Identity, BurstCenter, FVector(Diameter, Diameter, 0.022)) * SectorTransform);
	HazardMaterial->SetVectorParameterValue(TEXT("Tint"), Violet);
	HazardMaterial->SetScalarParameterValue(TEXT("Strength"), 1.4f);
	BurstZone->SetVisibility(true);
}

void APulseBoss::WarnLaser(const FVector& LocalTarget, float Delay)
{
	State = EPulseBossState::LaserWarning;
	TimeLeft = Delay;
	BurstCenter = FVector(LocalTarget.X, LocalTarget.Y, 2.0);
	const float Diameter = LaserRadius * 0.02f;
	BurstZone->SetWorldTransform(FTransform(FQuat::Identity, BurstCenter, FVector(Diameter, Diameter, 0.022)) * SectorTransform);
	HazardMaterial->SetVectorParameterValue(TEXT("Tint"), LaserWarning);
	HazardMaterial->SetScalarParameterValue(TEXT("Strength"), 2.5f);
	BurstZone->SetVisibility(true);
	LaserColumn->SetVisibility(false);
}

void APulseBoss::DrawLaserColumn(float Progress)
{
	constexpr float Ceiling = 715.0f;
	const float Length = FMath::Lerp(20.0f, Ceiling, FMath::Clamp(Progress, 0.0f, 1.0f));
	const FVector Center(BurstCenter.X, BurstCenter.Y, Ceiling - Length * 0.5f);
	LaserColumn->SetWorldTransform(FTransform(FQuat::Identity, Center, FVector(0.58, 0.58, Length / 100.0f)) * SectorTransform);
	LaserColumn->SetVisibility(true);
}

void APulseBoss::SpawnReinforcements()
{
	for (float Y : {-720.0f, 720.0f})
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		const FVector Position = SectorTransform.TransformPosition(FVector(SummonX, Y, 102.0f));
		if (APulseSentry* Unit = GetWorld()->SpawnActor<APulseSentry>(Position, SectorTransform.Rotator(), Params))
		{
			Unit->JoinBossEncounter();
			Reinforcements.Add(Unit);
			APulseImpactEffect::SpawnDestruction(*GetWorld(), Position, 0.72f);
		}
	}
	State = EPulseBossState::Summoned;
	TimeLeft = 6.0f;
}

int32 APulseBoss::GetReinforcementCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<APulseSentry>& Entry : Reinforcements)
	{
		if (const APulseSentry* Unit = Entry.Get(); Unit && Unit->IsAlive())
		{
			++Count;
		}
	}
	return Count;
}

void APulseBoss::ClearReinforcements()
{
	if (Reinforcements.IsEmpty())
	{
		return;
	}
	for (const TWeakObjectPtr<APulseSentry>& Entry : Reinforcements)
	{
		if (APulseSentry* Unit = Entry.Get(); Unit && Unit->IsAlive())
		{
			APulseImpactEffect::SpawnDestruction(*GetWorld(), Unit->GetActorLocation(), 0.60f);
			Unit->Destroy();
		}
	}
	Reinforcements.Reset();
	for (TActorIterator<APulseBolt> Bolt(GetWorld()); Bolt; ++Bolt)
	{
		if (Bolt->ActorHasTag(Pulse::ReinforcementBoltTag))
		{
			Bolt->Destroy();
		}
	}
}

void APulseBoss::BeginReboot(APulseCharacter* Player)
{
	bSecondPhase = true;
	State = EPulseBossState::Rebooting;
	NextPattern = 0;
	TimeLeft = RebootSeconds;
	Hazard->SetVisibility(false);
	BurstZone->SetVisibility(false);
	CoreTarget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->PlayAnimation(DeathPose, false);
	IndicatorMaterial->SetVectorParameterValue(TEXT("Tint"), LaserWarning);
	TrimMaterial->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.49f, 0.15f, 0.29f));
	APulseImpactEffect::SpawnDestruction(*GetWorld(), GetCoreLocation(), 1.7f);
	Pulse::PlaySound(this, ChargeSound, GetCoreLocation(), 0.85f, 0.71f);
	if (Player && Player->GetHealth() < 75.0f)
	{
		Player->RestoreShieldAtLeast(75.0f);
	}
}

void APulseBoss::ExposeCore()
{
	State = EPulseBossState::Vulnerable;
	TimeLeft = IsOverclocked() ? 2.10f : 2.30f;
	ExposureDamageRemaining = IsOverclocked() ? 128.0f : 112.0f;
	Hazard->SetVisibility(false);
	BurstZone->SetVisibility(false);
	LaserColumn->SetVisibility(false);
	Body->PlayAnimation(GuardPose, true);
	CoreMaterial->SetVectorParameterValue(TEXT("Tint"), Exposed);
	CoreMaterial->SetScalarParameterValue(TEXT("Strength"), 7.0f);
	IndicatorMaterial->SetVectorParameterValue(TEXT("Tint"), Exposed);
	Pulse::PlaySound(this, ImpactSound, Core->GetComponentLocation(), 0.56f, 1.30f);
}

FVector APulseBoss::GetCoreLocation() const { return Core->GetComponentLocation(); }

void APulseBoss::UpdateChestShield(float DeltaSeconds)
{
	const float Target = State == EPulseBossState::Vulnerable ? 1.0f : 0.0f;
	CoreOpenAlpha = FMath::FInterpConstantTo(CoreOpenAlpha, Target, DeltaSeconds, 5.0f);
	const float Travel = FMath::SmoothStep(0.0f, 1.0f, CoreOpenAlpha);
	for (int32 Wing = 0; Wing < Shutters.Num(); ++Wing)
	{
		const float Side = Wing == 0 ? -1.0f : 1.0f;
		Shutters[Wing]->SetRelativeLocationAndRotation(
			FVector(102 - 11.0f * Travel, Side * (24.0f + 60.0f * Travel), 273.0f),
			FRotator(0, Side * 36.0f * Travel, 0));
	}
	const ECollisionEnabled::Type CoreCollision = IsCoreOpen() ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision;
	if (CoreTarget->GetCollisionEnabled() != CoreCollision)
	{
		CoreTarget->SetCollisionEnabled(CoreCollision);
	}
}

void APulseBoss::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APulseGameMode* Mode = GetWorld()->GetAuthGameMode<APulseGameMode>();
	APulseCharacter* Player = Cast<APulseCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player || !Mode || Mode->GetMission() != EPulseMission::Boss || State == EPulseBossState::Defeated)
	{
		Hazard->SetVisibility(false);
		BurstZone->SetVisibility(false);
		LaserColumn->SetVisibility(false);
		ClearReinforcements();
		SetActorTickEnabled(false);
		return;
	}
	const FVector Position = Player->GetActorLocation();
	UpdateChestShield(DeltaSeconds);
	TimeLeft -= DeltaSeconds;
	if (State == EPulseBossState::Rebooting)
	{
		const float Charge = FMath::Clamp(1.0f - TimeLeft / RebootSeconds, 0.0f, 1.0f);
		Health = FMath::Lerp(0.0f, PhaseTwoHealth, Charge);
		IndicatorMaterial->SetScalarParameterValue(TEXT("Strength"), 1.5f + 4.5f * Charge);
		if (TimeLeft <= 0.0f)
		{
			APulseImpactEffect::SpawnDestruction(*GetWorld(), GetCoreLocation(), 1.15f);
			StartAttack(*Player);
		}
		return;
	}
	const FVector LocalPosition = SectorTransform.InverseTransformPosition(Position);
	if (State != EPulseBossState::Vulnerable)
	{
		FVector Next = LocalOrigin;
		Next.Y = FMath::FInterpConstantTo(SectorTransform.InverseTransformPosition(GetActorLocation()).Y,
			SideTarget, DeltaSeconds, IsOverclocked() ? 1060.0 : 720.0);
		SetActorLocation(SectorTransform.TransformPosition(Next));
	}
	const FRotator Facing(0, (Position - GetActorLocation()).Rotation().Yaw, 0);
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Facing, DeltaSeconds, 5.5f));
	if (State == EPulseBossState::Summoned && (TimeLeft <= 0.0f || GetReinforcementCount() == 0))
	{
		ClearReinforcements();
		ExposeCore();
		return;
	}
	if (State == EPulseBossState::LaserDescending)
	{
		DrawLaserColumn(1.0f - TimeLeft / LaserFallSeconds);
	}

	if (State == EPulseBossState::Sweeping)
	{
		const float PreviousX = WaveX;
		const float WaveSpeed = IsOverclocked() ? 1775.0f : 1430.0f;
		WaveX = FMath::Max(FloorStart, WaveX - DeltaSeconds * WaveSpeed);
		Hazard->SetWorldLocation(SectorTransform.TransformPosition(FVector(WaveX, 0, 20)));
		const float FeetZ = LocalPosition.Z - Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		if (!bWaveHit && LocalPosition.X >= WaveX - 43.0f && LocalPosition.X <= PreviousX + 43.0f && FeetZ < 68.0f)
		{
			bWaveHit = true;
			UGameplayStatics::ApplyDamage(Player, IsOverclocked() ? 26.0f : 23.0f, nullptr, this, nullptr);
		}
		if (WaveX <= FloorStart)
		{
			if (--AttackPassesRemaining > 0)
			{
				WarnSweep(0.70f);
				Pulse::PlaySound(this, ChargeSound, Position, 0.72f, 1.44f);
			}
			else
			{
				ExposeCore();
			}
		}
		return;
	}
	if (TimeLeft > 0.0f)
	{
		return;
	}

	switch (State)
	{
	case EPulseBossState::LaneWarning:
		State = EPulseBossState::LaneStrike;
		Body->PlayAnimation(AttackPose, false);
		TimeLeft = 0.20f;
		HazardMaterial->SetScalarParameterValue(TEXT("Strength"), 8.0f);
		if (FMath::Abs(LocalPosition.Y - LockedY) <= LaneHalfWidth)
		{
			UGameplayStatics::ApplyDamage(Player, IsOverclocked() ? 29.0f : 24.0f, nullptr, this, nullptr);
		}
		Pulse::PlaySound(this, ImpactSound, Position, 0.74f, 0.82f);
		break;
	case EPulseBossState::SweepWarning:
		State = EPulseBossState::Sweeping;
		Body->PlayAnimation(AttackPose, false);
		bWaveHit = false;
		WaveX = FloorEnd;
		ShowHazard(FVector(WaveX, 0, 20), FVector(0.70, 27.2, 0.4), Sweep, 7.0f);
		Pulse::PlaySound(this, ImpactSound, Position, 0.74f, 0.95f);
		break;
	case EPulseBossState::BurstWarning:
		State = EPulseBossState::BurstStrike;
		TimeLeft = 0.22f;
		Body->PlayAnimation(AttackPose, false);
		HazardMaterial->SetScalarParameterValue(TEXT("Strength"), 7.0f);
		if (FVector::DistSquared2D(LocalPosition, BurstCenter) <= FMath::Square(BurstRadius))
		{
			UGameplayStatics::ApplyDamage(Player, IsOverclocked() ? 27.0f : 25.0f, nullptr, this, nullptr);
		}
		Pulse::PlaySound(this, ImpactSound, Position, 0.75f, 0.71f);
		break;
	case EPulseBossState::BurstStrike:
		if (--AttackPassesRemaining > 0)
		{
			WarnBurst(LocalPosition, 1.10f);
			Pulse::PlaySound(this, ChargeSound, Position, 0.72f, 1.44f);
			break;
		}
		ExposeCore();
		break;
	case EPulseBossState::LaneStrike:
		ExposeCore();
		break;
	case EPulseBossState::LaserWarning:
		State = EPulseBossState::LaserDescending;
		TimeLeft = LaserFallSeconds;
		Body->PlayAnimation(AttackPose, false);
		DrawLaserColumn(0.0f);
		break;
	case EPulseBossState::LaserDescending:
		State = EPulseBossState::LaserImpact;
		TimeLeft = 0.22f;
		HazardMaterial->SetScalarParameterValue(TEXT("Strength"), 5.4f);
		if (FVector::DistSquared2D(LocalPosition, BurstCenter) <= FMath::Square(LaserRadius))
		{
			UGameplayStatics::ApplyDamage(Player, 18.0f, nullptr, this, nullptr);
		}
		Pulse::PlaySound(this, ImpactSound, SectorTransform.TransformPosition(BurstCenter), 0.65f, 1.15f);
		break;
	case EPulseBossState::LaserImpact:
		if (--AttackPassesRemaining > 0)
		{
			WarnLaser(LocalPosition, 0.74f);
			Pulse::PlaySound(this, ChargeSound, Position, 0.64f, 1.34f);
			break;
		}
		ExposeCore();
		break;
	case EPulseBossState::SummonWarning:
		SpawnReinforcements();
		break;
	case EPulseBossState::Vulnerable:
		StartAttack(*Player);
		break;
	default:
		break;
	}
}

float APulseBoss::TakeDamage(float Damage, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer)
{
	APulseGameMode* Mode = GetWorld()->GetAuthGameMode<APulseGameMode>();
	if (!Mode || Mode->GetMission() != EPulseMission::Boss || !IsCoreOpen()
		|| Damage <= 0.0f || !Event.IsOfType(FPointDamageEvent::ClassID))
	{
		return 0.0f;
	}
	const FPointDamageEvent& Hit = static_cast<const FPointDamageEvent&>(Event);
	if (Hit.HitInfo.GetComponent() != CoreTarget)
	{
		return 0.0f;
	}
	const float PreviousHealth = Health;
	Health = FMath::Max(0.0f, Health - FMath::Min(Damage, ExposureDamageRemaining));
	const float Applied = PreviousHealth - Health;
	ExposureDamageRemaining -= Applied;
	if (Health <= 0.0f)
	{
		if (!bSecondPhase)
		{
			BeginReboot(Cast<APulseCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)));
			return Applied;
		}
		State = EPulseBossState::Defeated;
		Hazard->SetVisibility(false);
		BurstZone->SetVisibility(false);
		LaserColumn->SetVisibility(false);
		ClearReinforcements();
		Body->PlayAnimation(DeathPose, false);
		Core->SetVisibility(false);
		CoreTarget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		for (const auto* Group : {&Armor, &AlloyTrim, &Shutters, &Indicators})
		{
			for (UStaticMeshComponent* Piece : *Group)
			{
				Piece->SetVisibility(false);
			}
		}
		CoreMaterial->SetScalarParameterValue(TEXT("Strength"), 0.15f);
		APulseImpactEffect::SpawnDestruction(*GetWorld(), Hit.HitInfo.ImpactPoint + Hit.HitInfo.ImpactNormal * 20.0f, 2.3f);
		Mode->FinishMission(true, 0.90f);
	}
	else if (ExposureDamageRemaining <= 0.0f)
	{
		if (const APulseCharacter* Player = Cast<APulseCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			StartAttack(*Player);
		}
	}
	return Applied;
}
