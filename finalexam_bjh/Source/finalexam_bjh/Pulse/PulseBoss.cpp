#include "PulseBoss.h"

#include "PulseAssets.h"
#include "PulseCharacter.h"
#include "PulseDrone.h"
#include "PulseGameMode.h"
#include "PulseImpactEffect.h"
#include "PulseSentry.h"
#include "Algo/RandomShuffle.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/InstancedStaticMeshComponent.h"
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
	constexpr float GapHalfWidth = 185.0f;
	constexpr float RoomHalfWidth = 1360.0f;
	constexpr float HighBeamZ = 169.0f;
	constexpr float CrossfireWarning = 0.88f;
	constexpr float CrossfireTravel = 0.24f;
	constexpr float CrossfireDuration = CrossfireWarning + CrossfireTravel + 0.31f;
	constexpr float DetonationTime = 1.55f;
	constexpr float FinaleDuration = 3.35f;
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
		Armor.Add(Shell(*FString::Printf(TEXT("ShoulderBridge_%d"), Wing),
			FVector(-24, Side * 66, 293), FVector(0.64, 0.87, 0.45), FRotator(0, 0, Side * 9)));
		Armor.Add(Shell(*FString::Printf(TEXT("RibGuard_%d"), Wing),
			FVector(13, Side * 43, 222), FVector(0.73, 0.36, 0.83), FRotator(-12, 0, -Side * 17)));
		AlloyTrim.Add(Shell(*FString::Printf(TEXT("CheekGuard_%d"), Wing),
			FVector(18, Side * 28, 357), FVector(0.41, 0.14, 0.47), FRotator(12, Side * 17, Side * 10)));

		// Each fin, its beveled edge and illuminated vents share one shoulder hinge.
		USceneComponent* Pivot = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("WingPivot_%d"), Wing));
		Pivot->SetupAttachment(Chassis);
		Pivot->SetRelativeLocation(FVector(-30, Side * 93, 286));
		Pivot->SetRelativeRotation(FRotator(-12, Side * 10, Side * 24));
		WingPivots.Add(Pivot);
		UStaticMeshComponent* Fin = Shell(*FString::Printf(TEXT("WingArmor_%d"), Wing),
			FVector(0, Side * 13, 12), FVector(0.56, 0.41, 1.68), FRotator::ZeroRotator);
		Fin->SetupAttachment(Pivot);
		Armor.Add(Fin);
		UStaticMeshComponent* Edge = Shell(*FString::Printf(TEXT("WingTrim_%d"), Wing),
			FVector(23, Side * 30, 12), FVector(0.17, 0.12, 1.55), FRotator::ZeroRotator);
		Edge->SetupAttachment(Pivot);
		AlloyTrim.Add(Edge);
		for (int32 Vent = 0; Vent < 3; ++Vent)
		{
			UStaticMeshComponent* Strip = Part(*FString::Printf(TEXT("Vent_%d_%d"), Wing, Vent),
				Pulse::Cube(), FVector(29, Side * 10, 40 + Vent * 13), FVector(0.035, 0.23, 0.055));
			Strip->SetupAttachment(Pivot);
			Indicators.Add(Strip);
		}
		Indicators.Add(Part(*FString::Printf(TEXT("ShoulderLight_%d"), Wing),
			Pulse::Cube(), FVector(43, Side * 75, 316), FVector(0.028, 0.26, 0.065)));
		Shutters.Add(Shell(*FString::Printf(TEXT("CoreShutter_%d"), Wing),
			FVector(102, Side * 24, 273), FVector(0.21, 0.48, 0.86), FRotator::ZeroRotator));
	}
	Armor.Add(Shell(TEXT("CoreHousing"), FVector(47, 0, 273), FVector(0.65, 1.38, 1.15), FRotator::ZeroRotator));
	Armor.Add(Shell(TEXT("AbdominalPlate"), FVector(26, 0, 201), FVector(0.51, 0.81, 0.56), FRotator(-12, 0, 0)));
	Armor.Add(Shell(TEXT("NeckCollar"), FVector(0, 0, 333), FVector(0.69, 0.85, 0.24), FRotator::ZeroRotator));
	Armor.Add(Shell(TEXT("HelmetCrest"), FVector(1, 0, 367), FVector(0.64, 0.62, 0.63), FRotator(-8, 0, 0)));
	AlloyTrim.Add(Shell(TEXT("HelmetJaw"), FVector(22, 0, 344), FVector(0.47, 0.50, 0.18), FRotator(8, 0, 0)));
	Indicators.Add(Part(TEXT("HelmetVisor"), Pulse::Cube(), FVector(36, 0, 365), FVector(0.08, 0.53, 0.066)));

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
	GateWing = Part(TEXT("GateWing"), Pulse::Cube(), FVector::ZeroVector, FVector::OneVector);
	GateWing->SetAbsolute(true, true, true);
	GateWing->SetVisibility(false);
	Reactor = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ReactorIris"));
	Reactor->SetupAttachment(Chassis);
	Reactor->SetAbsolute(true, true, true);
	Reactor->SetStaticMesh(Pulse::Cube());
	Reactor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Reactor->SetCastShadow(false);
	Hazard->SetVisibility(false);
	BurstZone = Part(TEXT("BurstZone"), Pulse::Cylinder(), FVector::ZeroVector, FVector::OneVector);
	BurstZone->SetAbsolute(true, true, true);
	BurstZone->SetVisibility(false);
	LaserColumn = Part(TEXT("CeilingLaser"), Pulse::Cylinder(), FVector::ZeroVector, FVector::OneVector);
	LaserColumn->SetAbsolute(true, true, true);
	LaserColumn->SetVisibility(false);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		FWallLaser& Laser = WallLasers[Index];
		Laser.Emitter = Part(*FString::Printf(TEXT("WallEmitter%d"), Index), Pulse::Sphere(), FVector::ZeroVector, FVector::OneVector);
		Laser.Beam = Part(*FString::Printf(TEXT("WallBeam%d"), Index), Pulse::Cylinder(), FVector::ZeroVector, FVector::OneVector);
		Laser.Highlight = Part(*FString::Printf(TEXT("WallHighlight%d"), Index), Pulse::Cylinder(), FVector::ZeroVector, FVector::OneVector);
		Laser.Path = Part(*FString::Printf(TEXT("WallPath%d"), Index), Pulse::Cube(), FVector::ZeroVector, FVector::OneVector);
		for (UStaticMeshComponent* Piece : {Laser.Emitter, Laser.Beam, Laser.Highlight, Laser.Path})
		{
			Piece->SetAbsolute(true, true, true);
			Piece->SetVisibility(false);
		}
	}
}

void APulseBoss::BeginPlay()
{
	Super::BeginPlay();
	UMaterialInstanceDynamic* UnderArmor = Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.045f, 0.063f, 0.095f), 1.0f, 0.45f);
	for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
	{
		Body->SetMaterial(Slot, UnderArmor);
	}
	UMaterialInstanceDynamic* ArmorMaterial = Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.095f, 0.13f, 0.21f), 1.0f, 0.52f);
	TrimMaterial = Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.38f, 0.27f, 0.14f), 1.0f, 0.71f);
	// Mount each plate in bone space. The two legs use mirrored bone axes.
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (const FString& Suffix : {FString(TEXT("_l")), FString(TEXT("_r"))})
	{
		Body->HideBoneByName(FName(*(TEXT("upperarm") + Suffix)), PBO_None);
		const auto LegPlate = [this, &Skeleton, &Suffix](const TCHAR* Bone, const TCHAR* Tip,
			float Center, float Length, float Width, bool bTrim)
		{
			const FName Parent(*(Bone + Suffix));
			const int32 EndIndex = Skeleton.FindBoneIndex(FName(*(Tip + Suffix)));
			if (EndIndex == INDEX_NONE || !Body->DoesSocketExist(Parent)) return;
			const FVector Axis = Skeleton.GetRefBonePose()[EndIndex].GetTranslation();
			UStaticMeshComponent* Plate = NewObject<UStaticMeshComponent>(this);
			Plate->SetupAttachment(Body, Parent);
			Plate->SetStaticMesh(Armor[0]->GetStaticMesh());
			Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Plate->SetCastShadow(false);
			Plate->SetRelativeLocationAndRotation(Axis * Center, FRotationMatrix::MakeFromX(Axis).Rotator());
			Plate->SetRelativeScale3D(FVector(Axis.Size() * Length, Width, Width) / 100.0f);
			Plate->RegisterComponent();
			(bTrim ? AlloyTrim : Armor).Add(Plate);
		};
		LegPlate(TEXT("thigh"), TEXT("calf"), 0.51f, 0.78f, 25, false);
		LegPlate(TEXT("calf"), TEXT("foot"), 0.03f, 0.33f, 25, true);
		LegPlate(TEXT("calf"), TEXT("foot"), 0.54f, 0.78f, 21, false);
		LegPlate(TEXT("calf"), TEXT("foot"), 0.77f, 0.10f, 22, true);
		LegPlate(TEXT("foot"), TEXT("ball"), 0.38f, 1.88f, 18, false);
	}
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
	GateWing->SetMaterial(0, HazardMaterial);
	BurstZone->SetMaterial(0, HazardMaterial);
	LaserMaterial = Pulse::MakeMaterial(this, Pulse::Emissive(), LaserFlash, 7.5f);
	LaserColumn->SetMaterial(0, LaserMaterial);
	WallMaterial = Pulse::MakeMaterial(this, Pulse::Emissive(), FLinearColor(1.0f, 0.26f, 0.015f), 2.0f);
	UMaterialInstanceDynamic* HotCenter = Pulse::MakeMaterial(this, Pulse::Emissive(), FLinearColor(1.0f, 0.82f, 0.42f), 65.0f);
	for (FWallLaser& Laser : WallLasers)
	{
		Laser.Emitter->SetMaterial(0, WallMaterial);
		Laser.Path->SetMaterial(0, WallMaterial);
		Laser.Beam->SetMaterial(0, WallMaterial);
		Laser.Highlight->SetMaterial(0, HotCenter);
	}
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
	BuildReactor();
	StartAttack(Player);
}

void APulseBoss::BuildReactor()
{
	ReactorMaterial = Pulse::MakeMaterial(this, Pulse::Emissive(), Violet, 2.2f);
	Reactor->SetMaterial(0, ReactorMaterial);
	Reactor->SetWorldTransform(FTransform(FVector(12142, 0, 386)) * SectorTransform);
	for (int32 Index = 0; Index < 48; ++Index)
	{
		const FRotator Rotation(0, 0, Index * 7.5f);
		if (Index % 6 != 0)
		{
			Reactor->AddInstance(FTransform(Rotation, Rotation.RotateVector(FVector(0, 262, 0)), FVector(0.08, 0.13, 0.32)));
		}
		if (Index % 3 == 0)
		{
			Reactor->AddInstance(FTransform(Rotation, Rotation.RotateVector(FVector(0, 306, 0)), FVector(0.12, 0.52, 0.10)));
		}
	}
}

void APulseBoss::UpdateReactor(float DeltaSeconds)
{
	const bool bCharging = State == EPulseBossState::Rebooting;
	const bool bOpen = State == EPulseBossState::Vulnerable;
	const float Speed = bCharging ? 155.0f : (bSecondPhase ? -38.0f : 19.0f);
	ReactorAngle += DeltaSeconds * (bOpen ? 5.0f : Speed);
	Reactor->SetWorldRotation(SectorTransform.GetRotation() * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(ReactorAngle)));
	ReactorMaterial->SetVectorParameterValue(TEXT("Tint"), bOpen ? Exposed : (bSecondPhase ? LaserWarning : Violet));
	ReactorMaterial->SetScalarParameterValue(TEXT("Strength"), bCharging ? 3.5f + 2.0f * FMath::Sin(TimeLeft * 15.0f) : 2.2f);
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
	if (Patterns.IsEmpty())
	{
		Patterns = {EPulseBossState::BurstWarning, EPulseBossState::LaneWarning};
		if (bOverclocked)
		{
			Patterns.Add(EPulseBossState::SummonWarning);
			Patterns.Add(EPulseBossState::LaserWarning);
		}
		Algo::RandomShuffle(Patterns);
		Patterns.Insert(EPulseBossState::SweepWarning, FMath::RandBool() ? Patterns.Num() : Patterns.Num() - 1);
		// Introduce each new mechanic before a fast player can finish the phase.
		Patterns.Insert(bOverclocked ? EPulseBossState::GateWarning : EPulseBossState::HighWarning, Patterns.Num() - 1);
	}
	State = Patterns.Pop();
	if (bOverclocked)
	{
		StartCrossfire(LocalPlayer);
	}
	AttackPassesRemaining = bOverclocked ? 2 : 1;
	bMoveRight = !bMoveRight;
	SideTarget = (bMoveRight ? 1.0f : -1.0f) * (bOverclocked ? 625.0f : 460.0f);
	TimeLeft = bOverclocked ? 0.91f : 1.24f;
	Body->PlayAnimation(bMoveRight ? StrafeLeftPose : StrafeRightPose, true);
	if (State == EPulseBossState::BurstWarning)
	{
		WarnBurst(LocalPlayer, TimeLeft + 0.34f);
	}
	else if (State == EPulseBossState::SweepWarning || State == EPulseBossState::HighWarning)
	{
		WarnSweep(State, 1.35f);
	}
	else if (State == EPulseBossState::GateWarning)
	{
		AttackPassesRemaining = 1;
		LockedY = FMath::Clamp(LockedY + (LockedY > 0 ? -460.0f : 460.0f), -980.0f, 980.0f);
		WarnSweep(State, 1.65f);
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
		WarnLane(LocalPlayer.Y, TimeLeft);
	}
	Pulse::PlaySound(this, ChargeSound, Player.GetActorLocation(), 0.72f, bOverclocked ? 1.32f : 0.88f);
}

void APulseBoss::WarnLane(float TargetY, float Delay)
{
	State = EPulseBossState::LaneWarning;
	LockedY = TargetY;
	TimeLeft = Delay;
	ShowHazard(FVector((FloorStart + FloorEnd) * 0.5f, LockedY, 1.8),
		FVector((FloorEnd - FloorStart) / 100.0f, LaneHalfWidth * 0.02f, 0.023), Warning, 1.6f);
}

void APulseBoss::WarnSweep(EPulseBossState Type, float Delay)
{
	State = WaveType = Type;
	TimeLeft = Delay;
	PositionWave(FloorEnd);
	HazardMaterial->SetScalarParameterValue(TEXT("Strength"), 2.2f);
}

void APulseBoss::PositionWave(float X)
{
	if (WaveType == EPulseBossState::GateWarning)
	{
		const float Left = LockedY - GapHalfWidth;
		const float Right = LockedY + GapHalfWidth;
		ShowHazard(FVector(X, (Left - RoomHalfWidth) * 0.5f, 150),
			FVector(0.26, (Left + RoomHalfWidth) / 100, 3), LaserWarning, 3.0f);
		GateWing->SetWorldTransform(FTransform(FQuat::Identity, FVector(X, (Right + RoomHalfWidth) * 0.5f, 150),
			FVector(0.26, (RoomHalfWidth - Right) / 100, 3)) * SectorTransform);
		GateWing->SetVisibility(true);
		return;
	}
	const bool bHigh = WaveType == EPulseBossState::HighWarning;
	ShowHazard(FVector(X, 0, bHigh ? HighBeamZ : 20.0f), FVector(0.70, 27.2, bHigh ? 0.16 : 0.40),
		bHigh ? LaserWarning : Sweep, 5.0f);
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

void APulseBoss::StartCrossfire(const FVector& Target)
{
	CrossfireTime = 0.0f;
	bCrossfireHit = false;
	WallMaterial->SetScalarParameterValue(TEXT("Strength"), 1.4f);
	// Reduce the crossing angle near the gate and stage so both lines stay on the floor.
	const double Margin = FMath::Max(0.0, FMath::Min(Target.X - FloorStart, FloorEnd - Target.X));
	const double Slope = FMath::Min(0.16, Margin / (RoomHalfWidth + FMath::Abs(Target.Y)));
	for (int32 Index = 0; Index < 2; ++Index)
	{
		FWallLaser& Laser = WallLasers[Index];
		const double Side = Index == 0 ? -1.0 : 1.0;
		const double WallY = Side * RoomHalfWidth;
		Laser.Start = FVector(Target.X + Side * Slope * (WallY - Target.Y), WallY, 96);
		Laser.End = FVector(Target.X + Side * Slope * (-WallY - Target.Y), -WallY, 96);
		const FVector Direction = Laser.End - Laser.Start;
		FVector Ground = (Laser.Start + Laser.End) * 0.5;
		Ground.Z = 5.0;
		Laser.Path->SetWorldTransform(FTransform(Direction.Rotation(), Ground, FVector(Direction.Size() / 100, 0.28, 0.025)) * SectorTransform);
		Laser.Emitter->SetWorldTransform(FTransform(FQuat::Identity, Laser.Start, FVector(0.68)) * SectorTransform);
		Laser.Path->SetVisibility(true);
		Laser.Emitter->SetVisibility(true);
		Laser.Beam->SetVisibility(false);
	}
}

void APulseBoss::UpdateCrossfire(APulseCharacter& Player, const FVector& Position, float DeltaSeconds)
{
	const float PreviousTime = CrossfireTime;
	CrossfireTime += DeltaSeconds;
	if (CrossfireTime < CrossfireWarning)
	{
		WallMaterial->SetScalarParameterValue(TEXT("Strength"), 2.5f + 1.3f * FMath::Sin(CrossfireTime * 24));
		return;
	}
	if (PreviousTime < CrossfireWarning)
	{
		WallMaterial->SetScalarParameterValue(TEXT("Strength"), 15.0f);
		Pulse::PlaySound(this, ImpactSound, Player.GetActorLocation(), 0.55f, 1.65f);
	}
	const float Reach = FMath::Clamp((CrossfireTime - CrossfireWarning) / CrossfireTravel, 0.001f, 1.0f);
	const float Radius = Player.GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float AxisHeight = Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Radius;
	for (FWallLaser& Laser : WallLasers)
	{
		const FVector Tip = FMath::Lerp(Laser.Start, Laser.End, Reach);
		const FVector Span = Tip - Laser.Start;
		const FQuat Rotation = FRotationMatrix::MakeFromZ(Span).ToQuat();
		const FVector Midpoint = (Laser.Start + Tip) * 0.5;
		const double Length = Span.Size() / 100;
		Laser.Beam->SetWorldTransform(FTransform(Rotation, Midpoint, FVector(0.24, 0.24, Length)) * SectorTransform);
		// Place the hot streak on the approach side, facing the arena entrance.
		Laser.Highlight->SetWorldTransform(FTransform(Rotation, Midpoint + FVector(-11, 0, 2),
			FVector(0.10, 0.10, Length)) * SectorTransform);
		Laser.Beam->SetVisibility(true);
		Laser.Highlight->SetVisibility(true);
		FVector Nearest = Position;
		Nearest.Z = FMath::Clamp(Laser.Start.Z, Position.Z - AxisHeight, Position.Z + AxisHeight);
		if (!bCrossfireHit && FMath::PointDistToSegment(Nearest, Laser.Start, Tip) <= Radius + 16.0f)
		{
			bCrossfireHit = true;
			UGameplayStatics::ApplyDamage(&Player, 18.0f, nullptr, this, nullptr);
		}
	}
	if (CrossfireTime >= CrossfireDuration)
	{
		StopCrossfire();
	}
}

void APulseBoss::StopCrossfire()
{
	CrossfireTime = -1.0f;
	for (FWallLaser& Laser : WallLasers)
	{
		Laser.Emitter->SetVisibility(false);
		Laser.Highlight->SetVisibility(false);
		Laser.Path->SetVisibility(false);
		Laser.Beam->SetVisibility(false);
	}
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
	Patterns.Reset();
	TimeLeft = RebootSeconds;
	Hazard->SetVisibility(false);
	BurstZone->SetVisibility(false);
	CoreTarget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// The guard pose is already running when the exposed core breaks.
	// Tilt the whole chassis so the pilot mesh and the rigid shell stay together.
	RebootFacing = GetActorRotation();
	CoreMaterial->SetVectorParameterValue(TEXT("Tint"), LaserWarning);
	IndicatorMaterial->SetVectorParameterValue(TEXT("Tint"), LaserWarning);
	TrimMaterial->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.49f, 0.15f, 0.29f));
	APulseImpactEffect::SpawnDestruction(*GetWorld(), GetCoreLocation(), 1.7f);
	Pulse::PlaySound(this, ChargeSound, GetCoreLocation(), 0.85f, 0.71f);
	if (Player && Player->GetHealth() < 75.0f)
	{
		Player->RestoreShieldAtLeast(75.0f);
	}
}

void APulseBoss::UpdateReboot(float Charge)
{
	const float Dip = FMath::SmoothStep(0.0f, 0.23f, Charge) - FMath::SmoothStep(0.48f, 0.92f, Charge);
	FRotator Facing = RebootFacing;
	Facing.Pitch -= 9.0f * Dip;
	SetActorRotation(Facing);

	const float Deploy = FMath::SmoothStep(0.32f, 0.85f, Charge);
	for (int32 Wing = 0; Wing < WingPivots.Num(); ++Wing)
	{
		const float Side = Wing == 0 ? -1.0f : 1.0f;
		WingPivots[Wing]->SetRelativeRotation(FRotator(-12, Side * 10, Side * (24 - 63 * Deploy)));
	}
	IndicatorMaterial->SetScalarParameterValue(TEXT("Strength"), 0.55f + 5.45f * Deploy);
	CoreMaterial->SetScalarParameterValue(TEXT("Strength"), 0.5f + 4.5f * Deploy);
}

void APulseBoss::ExposeCore()
{
	StopCrossfire();
	GateWing->SetVisibility(false);
	State = EPulseBossState::Vulnerable;
	TimeLeft = IsOverclocked() ? 1.90f : 2.30f;
	ExposureDamageRemaining = IsOverclocked() ? 98.0f : 112.0f;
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
	if (State == EPulseBossState::Defeated)
	{
		UpdateDestruction(DeltaSeconds);
		return;
	}
	const APulseGameMode* Mode = GetWorld()->GetAuthGameMode<APulseGameMode>();
	APulseCharacter* Player = Cast<APulseCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player || !Mode || Mode->GetMission() != EPulseMission::Boss)
	{
		StopCrossfire();
		Hazard->SetVisibility(false);
		BurstZone->SetVisibility(false);
		LaserColumn->SetVisibility(false);
		ClearReinforcements();
		GateWing->SetVisibility(false);
		Reactor->SetVisibility(false);
		SetActorTickEnabled(false);
		return;
	}
	const FVector Position = Player->GetActorLocation();
	UpdateReactor(DeltaSeconds);
	UpdateChestShield(DeltaSeconds);
	TimeLeft -= DeltaSeconds;
	if (State == EPulseBossState::Rebooting)
	{
		const float Charge = FMath::Clamp(1.0f - TimeLeft / RebootSeconds, 0.0f, 1.0f);
		Health = FMath::Lerp(0.0f, PhaseTwoHealth, Charge);
		UpdateReboot(Charge);
		if (TimeLeft <= 0.0f)
		{
			APulseImpactEffect::SpawnDestruction(*GetWorld(), GetCoreLocation(), 1.15f);
			StartAttack(*Player);
		}
		return;
	}
	const FVector LocalPosition = SectorTransform.InverseTransformPosition(Position);
	if (IsCrossfireActive())
	{
		UpdateCrossfire(*Player, LocalPosition, DeltaSeconds);
		if (Player->IsDefeated()) return;
	}
	if (bSecondPhase && Health <= PhaseTwoHealth * 0.5f && !IsCrossfireActive())
	{
		const bool bSecondWave = State == EPulseBossState::HighWarning;
		const bool bGuardVolley = State == EPulseBossState::Summoned && TimeLeft <= 3.5f && TimeLeft + DeltaSeconds > 3.5f;
		const bool bLaserVolley = State == EPulseBossState::LaserWarning && AttackPassesRemaining == 2;
		const bool bSecondBurst = State == EPulseBossState::BurstWarning && AttackPassesRemaining == 1;
		if (bSecondWave || bGuardVolley || bLaserVolley || bSecondBurst)
		{
			StartCrossfire(LocalPosition);
		}
	}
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
		const float WaveSpeed = IsOverclocked() ? 1900.0f : 1430.0f;
		WaveX = FMath::Max(FloorStart, WaveX - DeltaSeconds * WaveSpeed);
		PositionWave(WaveX);
		const float HalfHeight = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		bool bInWave = LocalPosition.Z - HalfHeight < 68.0f;
		if (WaveType == EPulseBossState::HighWarning)
		{
			bInWave = LocalPosition.Z + HalfHeight > HighBeamZ - 8.0f;
		}
		else if (WaveType == EPulseBossState::GateWarning)
		{
			bInWave = FMath::Abs(LocalPosition.Y - LockedY) > GapHalfWidth;
		}
		if (!bWaveHit && LocalPosition.X >= WaveX - 43.0f && LocalPosition.X <= PreviousX + 43.0f && bInWave)
		{
			bWaveHit = true;
			UGameplayStatics::ApplyDamage(Player, IsOverclocked() ? 26.0f : 23.0f, nullptr, this, nullptr);
		}
		if (WaveX <= FloorStart)
		{
			if (--AttackPassesRemaining > 0)
			{
				WarnSweep(EPulseBossState::HighWarning, 1.1f);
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
	case EPulseBossState::HighWarning:
	case EPulseBossState::GateWarning:
		State = EPulseBossState::Sweeping;
		Body->PlayAnimation(AttackPose, false);
		bWaveHit = false;
		WaveX = FloorEnd;
		PositionWave(WaveX);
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
		if (--AttackPassesRemaining > 0)
		{
			WarnLane(LocalPosition.Y, 0.85f);
			Pulse::PlaySound(this, ChargeSound, Position, 0.72f, 1.44f);
			break;
		}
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

void APulseBoss::BeginDestruction()
{
	State = EPulseBossState::Defeated;
	CoreTarget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ArmorTarget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ClearReinforcements();
	BlastLight = NewObject<UPointLightComponent>(this);
	BlastLight->SetupAttachment(Chassis);
	BlastLight->SetRelativeLocation(FVector(160, 0, 270));
	BlastLight->SetLightColor(FLinearColor(0.15f, 0.65f, 1.0f));
	BlastLight->SetAttenuationRadius(1250.0f);
	BlastLight->SetCastShadows(false);
	BlastLight->RegisterComponent();

	FinaleCamera = GetWorld()->SpawnActor<ACameraActor>();
	UpdateDestruction(0.0f);
	if (APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0); Controller && FinaleCamera)
	{
		Controller->SetViewTargetWithBlend(FinaleCamera, 0.35f, VTBlend_Cubic);
	}
	Pulse::PlaySound(this, ChargeSound, GetCoreLocation(), 0.95f, 0.68f);
}

void APulseBoss::UpdateDestruction(float DeltaSeconds)
{
	const float PreviousTime = DestructionTime;
	DestructionTime += DeltaSeconds;
	const float AfterBlast = FMath::Max(0.0f, DestructionTime - DetonationTime);
	const float Charge = FMath::Min(DestructionTime / DetonationTime, 1.0f);
	const float Shock = FMath::Exp(-AfterBlast * 5.0f);
	const FVector Center = GetActorLocation() + FVector::UpVector * 242;
	if (FinaleCamera)
	{
		const float PullBack = FMath::SmoothStep(0.0f, 0.85f, AfterBlast);
		const float Distance = 880.0f - 165.0f * Charge + 420.0f * PullBack;
		const float Shake = AfterBlast > 0 ? 19.0f * Shock : 0.0f;
		const FVector Offset(-Distance, 160.0f - 140.0f * Charge + Shake * FMath::Sin(AfterBlast * 72),
			45.0f + Shake * FMath::Sin(AfterBlast * 91));
		const FVector Eye = Center + SectorTransform.TransformVectorNoScale(Offset);
		FinaleCamera->SetActorLocationAndRotation(Eye, (Center - Eye).Rotation());
		FinaleCamera->GetCameraComponent()->SetFieldOfView(69.0f + 7.0f * PullBack);
	}

	// Stagger the shoulder failures, then collapse the chest in one final flash.
	static constexpr float BlastTimes[] = {0.18f, 0.59f, 0.92f, 1.17f, 1.36f, DetonationTime};
	const FVector BlastOffsets[] = {{65, -94, 315}, {53, 92, 310}, {95, -48, 254},
		{45, 14, 354}, {98, 51, 268}, {65, 0, 247}};
	while (NextBlast < UE_ARRAY_COUNT(BlastTimes) && DestructionTime >= BlastTimes[NextBlast])
	{
		const FVector Origin = GetActorTransform().TransformPosition(BlastOffsets[NextBlast]);
		const bool bFinal = NextBlast == UE_ARRAY_COUNT(BlastTimes) - 1;
		APulseImpactEffect::SpawnDestruction(*GetWorld(), Origin, bFinal ? 4.6f : 0.85f + NextBlast * 0.15f);
		Pulse::PlaySound(this, ImpactSound, Origin, bFinal ? 1.5f : 0.62f, bFinal ? 0.48f : 1.25f - NextBlast * 0.12f);
		if (bFinal)
		{
			// Fragment motion and floor checks below use chassis-local coordinates.
			for (const auto* Group : {&Armor, &AlloyTrim})
			{
				for (UStaticMeshComponent* Piece : *Group)
				{
					if (Piece->GetAttachParent() != Chassis)
					{
						Piece->AttachToComponent(Chassis, FAttachmentTransformRules::KeepWorldTransform);
					}
				}
			}
			Core->SetVisibility(false);
			Body->SetVisibility(false);
			Reactor->SetVisibility(false);
			BlastLight->SetLightColor(FLinearColor(1.0f, 0.32f, 0.055f));
			for (UStaticMeshComponent* Indicator : Indicators)
			{
				Indicator->SetVisibility(false);
			}
		}
		++NextBlast;
	}
	if (DestructionTime < DetonationTime)
	{
		const float Flicker = 0.5f + 0.5f * FMath::Sin(DestructionTime * 34.0f);
		Core->SetRelativeScale3D(FVector(0.48, 0.71, 0.71) * (1 + Charge * Charge * 1.8f));
		CoreMaterial->SetScalarParameterValue(TEXT("Strength"), 5 + Charge * 14 + Flicker * 5);
		BlastLight->SetIntensity(12000 + Charge * 105000 * Flicker);
		Reactor->AddLocalRotation(FRotator(0, 0, DeltaSeconds * (60 + 235 * Charge)));
		ReactorMaterial->SetScalarParameterValue(TEXT("Strength"), 1 + Flicker * 5);
		if (PreviousTime < 1.17f && DestructionTime >= 1.17f)
		{
			Body->PlayAnimation(DeathPose, false);
		}
		return;
	}

	BlastLight->SetIntensity(850000.0f * Shock);
	// Integrate only the part of this frame after detonation.
	const float Step = FMath::Min(DeltaSeconds, AfterBlast);
	int32 Fragment = 0;
	for (const auto* Group : {&Armor, &AlloyTrim, &Shutters})
	{
		for (UStaticMeshComponent* Piece : *Group)
		{
			const float Angle = Fragment * 2.4f;
			const FVector Velocity(100 + 175 * FMath::Cos(Angle), 510 * FMath::Sin(Angle),
				165 + 110 * (Fragment % 3) - 980 * (AfterBlast - Step * 0.5f));
			Piece->AddRelativeLocation(Velocity * Step);
			Piece->AddLocalRotation(FRotator(220, 130, 100 * FMath::Sin(Angle)) * Step);
			if (Piece->GetRelativeLocation().Z < 12)
			{
				Piece->SetVisibility(false);
			}
			++Fragment;
		}
	}
	if (DestructionTime >= FinaleDuration)
	{
		BlastLight->SetVisibility(false);
		SetActorTickEnabled(false);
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
		Mode->FinishMission(true, FinaleDuration);
		BeginDestruction();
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
