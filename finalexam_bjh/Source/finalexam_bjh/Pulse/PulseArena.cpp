#include "PulseArena.h"

#include "PulseAssets.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FVector ExitPoint(4310, 0, 90);
	const FVector BossGatePoint(8990, 0, 90);
	const FVector SupplyPoint(1960, -1010, 40);
	const FColor Frost(169, 236, 248);
	const FColor Amber(255, 177, 91);
	const FColor Violet(163, 129, 245);
	const FRotator FaceEntry(0, 180, 0);
}

APulseArena::APulseArena()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Structure"));
	RootComponent->SetMobility(EComponentMobility::Static);
	UStaticMesh* Cube = Pulse::Cube();
	UStaticMesh* Panel = Pulse::Panel();
	UStaticMesh* Cylinder = Pulse::Cylinder();
	if (!Panel)
	{
		Panel = Cube;
	}

	// Floor and the repeated bays give the player distinct distances to aim across.
	Part(Cube, FVector(1800, 0, -34), FVector(59, 28, 0.64), EFinish::Dark);
	for (int32 Bay = 0; Bay < 12; ++Bay)
	{
		const float X = -870.0f + Bay * 495.0f;
		for (int32 Lane = -2; Lane <= 2; ++Lane)
		{
			Part(Cube, FVector(X, Lane * 552.0f, -8), FVector(4.90, 5.44, 0.16), EFinish::Floor);
		}
		if (Bay % 2 == 0)
		{
			for (float Y : {-360.0f, 360.0f})
			{
				Part(Cube, FVector(X, Y, 0.4), FVector(3.2, 0.032, 0.009), EFinish::Teal, false);
			}
		}
	}
	for (float Side : {-1.0f, 1.0f})
	{
		Part(Cube, FVector(1800, Side * 1390, 365), FVector(59, 0.55, 7.3), EFinish::Dark);
		Part(Cube, FVector(1800, Side * 1335, 91), FVector(59, 0.32, 1.8), EFinish::Steel);
		Part(Cube, FVector(1800, Side * 1315, 178), FVector(59, 0.095, 0.08), EFinish::Teal, false);
		for (int32 Bay = 0; Bay < 7; ++Bay)
		{
			const float X = -1010 + 900.0f * Bay;
			Part(Cube, FVector(X, Side * 1295, 363), FVector(0.47, 1.85, 7.3), EFinish::Steel);
			Part(Cube, FVector(X + 390, Side * 1351, 432), FVector(6.3, 0.22, 2.42), EFinish::Floor, false);
			Part(Cube, FVector(X + 24, Side * 1198, 476), FVector(0.07, 0.035, 1.76), EFinish::Teal, false);
			Part(Cylinder, FVector(X + 360, Side * 1305, 596), FVector(0.35, 0.35, 7.9), EFinish::Steel, false,
				FRotator(90, 0, 0));
		}
	}
	Part(Cube, FVector(-1110, 0, 365), FVector(0.55, 28, 7.3), EFinish::Dark);
	Part(Cube, FVector(4590, -860, 365), FVector(0.55, 10.8, 7.3), EFinish::Dark);
	Part(Cube, FVector(1650, 0, 752), FVector(56, 28, 0.25), EFinish::Dark);
	for (int32 Bay = 0; Bay < 7; ++Bay)
	{
		const float X = -1010 + 900.0f * Bay;
		Part(Cube, FVector(X, 0, 697), FVector(0.58, 27, 0.86), EFinish::Steel);
		Part(Cube, FVector(X, 0, 644), FVector(0.34, 12, 0.20), EFinish::Dark, false);
		Part(Cube, FVector(X - 5, 0, 630), FVector(0.12, 11.5, 0.045), EFinish::White, false);
		Light(FVector(X - 35, 0, 590), FColor(197, 224, 255), 55000.0f, 1150.0f, Bay == 1 || Bay == 4);
	}
	Light(FVector(-730, -280, 320), FColor(172, 223, 255), 21000.0f, 780.0f);
	Light(FVector(2580, 950, 370), FColor(44, 226, 255), 34000.0f, 1000.0f);
	Light(FVector(4220, 0, 334), FColor(70, 253, 206), 34000.0f, 950.0f);
	Light(FVector(1000, 1140, 310), Amber, 24000.0f, 820.0f);

	// Offset cover maintains a central aim corridor and two navigable side lanes.
	Cover(FVector(1040, -565, 0), FVector(200, 445, 133));
	Cover(FVector(1350, 560, 0), FVector(205, 450, 135));
	Cover(FVector(1940, 180, 0), FVector(150, 265, 103));
	Cover(FVector(2520, -535, 0), FVector(208, 425, 132));
	Cover(FVector(2830, 565, 0), FVector(205, 390, 145));
	Cover(FVector(3400, -240, 0), FVector(156, 295, 110));

	for (float Side : {-1.0f, 1.0f})
	{
		Part(Panel, FVector(4090, Side * 425, 168), FVector(1.35, 2.3, 3.37), EFinish::Steel);
		Part(Cube, FVector(4020, Side * 330, 170), FVector(0.055, 0.10, 2.8), EFinish::Exit, false);
		for (int32 Mark = 0; Mark < 6; ++Mark)
		{
			Part(Cube, FVector(3850 + 36.0f * Mark, Side * 265, 1), FVector(0.15, 0.8, 0.012),
				EFinish::Amber, false, FRotator(0, Side * 34, 0));
		}
	}
	Part(Panel, FVector(4100, 0, 364), FVector(1.45, 10.55, 0.88), EFinish::Steel);
	Part(Cube, FVector(4025, 0, 327), FVector(0.075, 6.2, 0.08), EFinish::Exit, false);
	ExitDoor = Part(Cube, FVector(4160, 0, 159), FVector(0.32, 6.25, 3.18), EFinish::Dark);
	for (float Y : {-290.0f, 290.0f})
	{
		Part(Cube, FVector(4138, Y, 155), FVector(0.07, 0.075, 2.72), EFinish::Exit, false);
	}
	Sign(TEXT("07  /  CONTAINMENT"), FVector(-170, 1320, 405), FRotator(0, -90, 0), 43, Frost);
	Sign(TEXT("01  /  TRAINING LINE"), FVector(100, -1306, 470), FRotator(0, 90, 0), 26, Frost);
	Sign(TEXT("02  /  DRONE HANGAR"), FVector(1510, 1310, 405), FRotator(0, -90, 0), 36, Frost);
	Sign(TEXT("03  /  TRANSIT"), FVector(3020, -1313, 420), FRotator(0, 90, 0), 36, Frost);
	Sign(TEXT("EXIT  /  07"), FVector(4032, 0, 376), FaceEntry, 35, Frost);
	Sign(TEXT("LOCKED"), FVector(4135, 0, 170), FaceEntry, 30, Amber);

	Part(Cylinder, SupplyPoint - FVector(0, 0, 32), FVector(1.65, 1.65, 0.16), EFinish::Dark, false);
	Part(Cylinder, SupplyPoint - FVector(0, 0, 21), FVector(1.44, 1.44, 0.04), EFinish::Teal, false);
	SupplyPieces.Add(Part(Panel, SupplyPoint + FVector(0, 0, 10), FVector(0.53, 0.39, 0.55), EFinish::Steel, false));
	SupplyPieces.Add(Part(Cube, SupplyPoint + FVector(0, 0, 34), FVector(0.37, 0.25, 0.08), EFinish::Teal, false));
	Sign(TEXT("CELL SUPPLY"), FVector(1740, -1020, 117), FaceEntry, 17, Frost);

	// Continue beyond the hangar without a level load.
	Part(Cube, FVector(4590, 860, 365), FVector(0.55, 10.8, 7.3), EFinish::Dark);
	Part(Cube, FVector(4590, 0, 490), FVector(0.55, 6.45, 4.80), EFinish::Steel);
	Part(Cube, FVector(4160, 0, 533), FVector(0.33, 6.29, 4.35), EFinish::Dark);
	for (float Side : {-1.0f, 1.0f})
	{
		Part(Cube, FVector(4160, Side * 855, 365), FVector(0.34, 10.86, 7.30), EFinish::Dark);
		Part(Cube, FVector(8465, Side * 1390, 365), FVector(80.5, 0.55, 7.3), EFinish::Dark);
		Part(Cube, FVector(8500, Side * 1358, 107), FVector(79.0, 0.15, 2.12), EFinish::Steel);
		Part(Cube, FVector(8500, Side * 1348, 205), FVector(79.0, 0.06, 0.11), EFinish::Amber, false);
		Part(Cube, FVector(8990, Side * 862, 365), FVector(0.58, 10.8, 7.3), EFinish::Dark);
		BossGateLights.Add(Part(Cube, FVector(8958, Side * 315, 174), FVector(0.14, 0.13, 3.36), EFinish::Exit, false));
	}
	Part(Cube, FVector(6905, 0, -23), FVector(41.7, 28, 0.46), EFinish::Floor);
	Part(Cube, FVector(10730, 0, -23), FVector(34.8, 28, 0.46), EFinish::Floor);
	Part(Cube, FVector(8500, 0, 741), FVector(79.0, 28, 0.22), EFinish::Dark);
	Part(Cube, FVector(12460, 0, 365), FVector(0.55, 28, 7.3), EFinish::Dark);
	Part(Cube, FVector(11855, 0, 60), FVector(3.80, 27.2, 1.2), EFinish::Steel);
	CoreBarrier = Part(Cube, FVector(11669, 0, 219), FVector(0.10, 28, 4.4), EFinish::Dark);
	CoreBarrier->SetVisibility(false);
	CoreBarrier->SetCastShadow(false);
	CoreBarrier->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CoreBarrier->SetCollisionResponseToAllChannels(ECR_Ignore);
	CoreBarrier->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Part(Cube, FVector(8990, 0, 537), FVector(0.58, 6.64, 3.92), EFinish::Steel);
	BossGate = Part(Cube, FVector(8990, 0, 170), FVector(0.46, 6.5, 3.4), EFinish::Steel);
	Sign(TEXT("08  /  CONDUIT DECK"), FVector(4700, 0, 430), FaceEntry, 33, Frost);
	Sign(TEXT("WARDEN CORE"), FVector(8950, 0, 403), FaceEntry, 38, Frost);
	Sign(TEXT("WARDEN  /  07"), FVector(12397, 0, 533), FaceEntry, 68, Amber);
	Cover(FVector(5550, 440, 0), FVector(245, 462, 147));
	Cover(FVector(6500, -530, 0), FVector(236, 540, 129));
	Cover(FVector(7310, 380, 0), FVector(260, 500, 155));
	Cover(FVector(8020, -455, 0), FVector(207, 399, 100));
	for (int32 Bay = 0; Bay < 8; ++Bay)
	{
		const float X = 5000.0f + Bay * 980.0f;
		Part(Cube, FVector(X, 0, 681), FVector(0.52, 27.3, 0.86), EFinish::Steel);
		Part(Cube, FVector(X - 5, 0, 634), FVector(0.12, 10.5, 0.055), EFinish::White, false);
		for (float Side : {-1.0f, 1.0f})
		{
			Part(Cube, FVector(X, Side * 1250, 330), FVector(0.46, 1.9, 6.6), EFinish::Steel);
			Part(Cube, FVector(X - 178, Side * 845, 0.7), FVector(3.6, 0.035, 0.012),
				Bay < 4 ? EFinish::Amber : EFinish::Teal, false);
		}
		Light(FVector(X - 75, Bay % 2 == 0 ? -440 : 440, 524),
			Bay < 4 ? FColor(184, 147, 250) : FColor(172, 140, 241), Bay < 4 ? 40500.0f : 34000.0f, 1120);
	}

	// Three alcoves give the relay route alternating lines of sight across the deck.
	for (int32 Bay = 0; Bay < 3; ++Bay)
	{
		const float X = 5550.0f + Bay * 1470.0f;
		const float Side = Bay == 1 ? 1.0f : -1.0f;
		const float Y = Side * 1060.0f;
		Part(Cube, FVector(X, Y, 0.5), FVector(7.4, 6.2, 0.009), EFinish::Steel, false);
		Part(Cube, FVector(X, Side * 1265, 320), FVector(7.8, 0.18, 3.4), EFinish::Dark);
		Part(Cube, FVector(X, Side * 1251, 453), FVector(7.0, 0.06, 0.075), EFinish::Violet, false);
		for (float End : {-1.0f, 1.0f})
		{
			Part(Cube, FVector(X + End * 385, Side * 1090, 183), FVector(0.40, 4.0, 3.66), EFinish::Steel);
			Part(Cube, FVector(X + End * 355, Side * 875, 177), FVector(0.085, 0.12, 2.8), EFinish::Violet, false);
		}
		Light(FVector(X, Side * 920, 245), Violet, 24000.0f, 620.0f);
	}
	Sign(TEXT("A / ACTIVE SUBJECT"), FVector(5565, -1245, 384), FRotator(0, 90, 0), 32, Frost);
	Sign(TEXT("B / SHIELDED SUBJECT"), FVector(7020, 1245, 384), FRotator(0, -90, 0), 32, Violet);
	Sign(TEXT("C / SHIELDED SUBJECT"), FVector(8490, -1245, 384), FRotator(0, 90, 0), 32, Violet);
	for (int32 Index = 0; Index < 5; ++Index)
	{
		const float X = 9340.0f + Index * 505.0f;
		for (float Side : {-1.0f, 1.0f})
		{
			Part(Cube, FVector(X, Side * 1210, 1.2), FVector(2.6, 0.072, 0.018), EFinish::Violet, false);
		}
	}
	for (float Side : {-1.0f, 1.0f})
	{
		Light(FVector(11720, Side * 620, 495), FColor(188, 158, 255), 65000.0f, 1000.0f);
		Light(FVector(11550, Side * 480, 275), FColor(156, 204, 255), 47000.0f, 730.0f);
		Part(Cube, FVector(12245, Side * 825, 300), FVector(0.16, 0.32, 4.85), EFinish::Violet, false);
	}
}

UStaticMeshComponent* APulseArena::Part(UStaticMesh* Shape, FVector P, FVector S, EFinish Style,
	bool bSolid, FRotator R)
{
	const FName Name(*FString::Printf(TEXT("Structure_%03d"), Pieces.Num()));
	UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetStaticMesh(Shape);
	Mesh->SetRelativeLocationAndRotation(P, R);
	Mesh->SetRelativeScale3D(S);
	Mesh->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Mesh->SetCastShadow(bSolid);
	Pieces.Add(Mesh);
	Finishes.Add(Style);
	return Mesh;
}

void APulseArena::Cover(FVector P, FVector Size)
{
	UStaticMesh* Cube = Pulse::Cube();
	Part(Cube, P + FVector(0, 0, Size.Z * 0.5), Size / 100.0, EFinish::Dark);
	Part(Cube, P + FVector(0, 0, Size.Z - 4), FVector(Size.X + 16, Size.Y + 16, 12) / 100.0, EFinish::Steel);
	for (float Side : {-1.0f, 1.0f})
	{
		const FVector Front = P + FVector(Side * (Size.X * 0.5 + 3), 0, Size.Z * 0.52);
		Part(Cube, Front, FVector(0.065, Size.Y / 125.0, Size.Z / 180.0), EFinish::Floor, false);
		Part(Cube, Front + FVector(Side * 5, 0, Size.Z * 0.23), FVector(0.036, Size.Y / 145.0, 0.046), EFinish::Amber, false);
		for (float Y : {-1.0f, 1.0f})
		{
			Part(Cube, P + FVector(0, Y * (Size.Y * 0.5 + 4), 19), FVector(Size.X / 99.0, 0.075, 0.16), EFinish::Steel, false);
		}
	}
}

void APulseArena::Sign(const TCHAR* Text, FVector P, FRotator R, float Size, FColor Color)
{
	const FName Name(*FString::Printf(TEXT("Sign_%d"), SignCount++));
	UTextRenderComponent* Label = CreateDefaultSubobject<UTextRenderComponent>(Name);
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocationAndRotation(P, R);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(Size);
	Label->SetTextRenderColor(Color);
	Label->SetText(FText::FromString(Text));
	if (FCString::Strcmp(Text, TEXT("LOCKED")) == 0)
	{
		ExitSign = Label;
	}
}

void APulseArena::Light(FVector P, FColor Color, float Intensity, float Radius, bool bShadow)
{
	const FName Name(*FString::Printf(TEXT("Luminaire_%d"), LightCount++));
	UPointLightComponent* LightSource = CreateDefaultSubobject<UPointLightComponent>(Name);
	LightSource->SetupAttachment(RootComponent);
	LightSource->SetMobility(EComponentMobility::Movable);
	LightSource->SetRelativeLocation(P);
	LightSource->SetLightColor(Color);
	LightSource->SetIntensity(Intensity * 0.6f);
	LightSource->SetAttenuationRadius(Radius);
	LightSource->SetCastShadows(bShadow);
}

void APulseArena::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyFinishes();
}

void APulseArena::BeginPlay()
{
	Super::BeginPlay();
	// The placed arena may have saved the old collision profile on this component.
	CoreBarrier->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CoreBarrier->SetCollisionResponseToAllChannels(ECR_Ignore);
	CoreBarrier->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	ApplyFinishes();
	AddCombatFillLights();
	AddLabDressing();
}

void APulseArena::AddLabDressing()
{
	TArray<FTransform> Frames, Panels, CableRuns, CoolSignals, WarmSignals;
	const auto Place = [](TArray<FTransform>& Group, FVector Center, FVector Size, FRotator Rotation = FRotator::ZeroRotator)
	{
		Group.Emplace(Rotation, Center, Size / 100.0);
	};

	// Equipment banks and cable trays along the hangar walls.
	for (float X : {340.0f, 1540.0f, 2690.0f, 3590.0f})
	{
		for (float Side : {-1.0f, 1.0f})
		{
			Place(Frames, FVector(X, Side * 1240, 150), FVector(325, 142, 300));
			Place(Panels, FVector(X, Side * 1162, 157), FVector(271, 11, 258));
			Place(CoolSignals, FVector(X, Side * 1156, 262), FVector(226, 4, 8));
			for (int32 Slat = 0; Slat < 6; ++Slat)
			{
				Place(Frames, FVector(X, Side * 1154, 79 + Slat * 22), FVector(213, 10, 5));
			}
			Place(CableRuns, FVector(X + 220, Side * 1232, 512), FVector(42, 42, 745), FRotator(90, 0, 0));
			Place(CableRuns, FVector(X + 278, Side * 1262, 512), FVector(28, 28, 660), FRotator(90, 0, 0));
		}
	}

	// Open containment bays built around the subjects and their control equipment.
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const float X = 5560 + Index * 1470.0f;
		const float Side = Index == 1 ? 1.0f : -1.0f;
		const float Y = Side * 1040.0f;
		Place(Frames, FVector(X, Y, 10), FVector(440, 244, 20));
		Place(Panels, FVector(X, Side * 953, 18), FVector(306, 72, 10));
		Place(CoolSignals, FVector(X, Side * 907, 11), FVector(335, 9, 5));
		Place(Frames, FVector(X, Y, 309), FVector(445, 92, 43));
		Place(CoolSignals, FVector(X, Side * 990, 294), FVector(362, 9, 12));
		for (float End : {-1.0f, 1.0f})
		{
			Place(Frames, FVector(X + End * 191, Y, 163), FVector(50, 76, 326));
			Place(Panels, FVector(X + End * 191, Side * 993, 154), FVector(38, 14, 268));
			Place(CoolSignals, FVector(X + End * 191, Side * 981, 178), FVector(10, 8, 138));
			Place(CableRuns, FVector(X + End * 145, Side * 1191, 458), FVector(36, 36, 433));
		}
		Place(Frames, FVector(X + 283, Side * 1120, 62), FVector(116, 91, 124));
		Place(Panels, FVector(X + 283, Side * 1100, 124), FVector(130, 116, 17), FRotator(0, 0, Side * 23));
		for (int32 Mark = 0; Mark < 4; ++Mark)
		{
			Place(WarmSignals, FVector(X + 251 + Mark * 20, Side * 1049, 134), FVector(12, 9, 5));
		}
	}
	for (float X : {5080.0f, 6030.0f, 6980.0f, 7930.0f, 8750.0f})
	{
		for (float Side : {-1.0f, 1.0f})
		{
			Place(CableRuns, FVector(X, Side * 1035, 655), FVector(34, 34, 945), FRotator(90, 0, 0));
			Place(Panels, FVector(X, Side * 710, 639), FVector(105, 380, 13));
			Place(WarmSignals, FVector(X, Side * 710, 631), FVector(15, 312, 6));
		}
	}

	// Recessed ceiling turbine and a matching calibration circle on the combat floor.
	const FVector Hub(10320, 0, 0);
	for (int32 Index = 0; Index < 64; ++Index)
	{
		const FRotator Turn(0, Index * 360.0f / 64, 0);
		const FVector Radial = Turn.Vector();
		Place(Frames, Hub + Radial * 855 + FVector(0, 0, 697), FVector(164, 84, 62), Turn);
		Place(Panels, Hub + Radial * 803 + FVector(0, 0, 661), FVector(45, 74, 13), Turn);
		Place(CoolSignals, Hub + Radial * 867 + FVector(0, 0, 664), FVector(12, 78, 6), Turn);
		Place(Frames, Hub + Radial * 805 + FVector(0, 0, 0.4), FVector(29, 79, 0.6), Turn);
		if (Index % 4 == 0)
		{
			Place(Panels, Hub + Radial * 580 + FVector(0, 0, 690), FVector(390, 54, 34), Turn);
			Place(CoolSignals, Hub + Radial * 395 + FVector(0, 0, 669), FVector(20, 48, 9), Turn);
			Place(CoolSignals, Hub + Radial * 805 + FVector(0, 0, 0.9), FVector(24, 6, 0.3), Turn);
		}
	}
	// Buttresses hug the walls so the entire wave lane stays traversable.
	for (float Side : {-1.0f, 1.0f})
	{
		for (float X : {9310.0f, 9970.0f, 10630.0f, 11290.0f})
		{
			Place(Frames, FVector(X, Side * 1332, 415), FVector(146, 54, 580));
			Place(Panels, FVector(X, Side * 1299, 404), FVector(105, 15, 357));
			Place(CoolSignals, FVector(X, Side * 1289, 404), FVector(14, 7, 301));
			const FRotator Brace(0, 0, Side * 52);
			Place(Frames, FVector(X, Side * 1155, 595), FVector(132, 72, 411), Brace);
			Place(WarmSignals, FVector(X, Side * 1121, 563), FVector(22, 9, 340), Brace);
		}
		for (int32 Fin = 0; Fin < 7; ++Fin)
		{
			const float Height = 480 - Fin * 50;
			const float Y = Side * (858 + Fin * 69);
			Place(Frames, FVector(12105, Y, 120 + Height * 0.5f), FVector(185, 62, Height));
			Place(Panels, FVector(12006, Y, 120 + Height * 0.5f), FVector(16, 52, Height - 12));
			Place(CoolSignals, FVector(11996, Y, 120 + Height * 0.5f), FVector(6, 9, Height - 48));
		}
	}

	// A segmented isolation ring frames Warden's platform.
	for (int32 Segment = 0; Segment < 24; ++Segment)
	{
		const float Angle = UE_TWO_PI * Segment / 24.0f;
		const FVector Radial(0, FMath::Cos(Angle), FMath::Sin(Angle));
		const FRotator Tangent(0, 0, -FMath::RadiansToDegrees(Angle));
		const FVector Center(12288, 0, 378);
		Place(Frames, Center + Radial * 297.0f, FVector(84, 59, 79), Tangent);
		Place(Panels, Center + FVector(-48, 0, 0) + Radial * 297.0f, FVector(15, 38, 68), Tangent);
		Place(Segment % 3 == 0 ? WarmSignals : CoolSignals, Center + FVector(-57, 0, 0) + Radial * 278.0f,
			FVector(10, 6, 52), Tangent);
	}
	for (float Side : {-1.0f, 1.0f})
	{
		Place(Frames, FVector(12210, Side * 700, 333), FVector(230, 305, 620));
		Place(Panels, FVector(12090, Side * 700, 345), FVector(18, 258, 500));
		Place(CoolSignals, FVector(12078, Side * 700, 354), FVector(8, 17, 425));
		Place(CableRuns, FVector(12130, Side * 897, 340), FVector(63, 63, 607));
		for (float X : {9450.0f, 10280.0f, 11110.0f})
		{
			Place(WarmSignals, FVector(X, Side * 1240, 2), FVector(695, 9, 3));
		}
	}

	const auto AddBatch = [this](UStaticMesh* Mesh, const TArray<FTransform>& Instances, UMaterialInterface* Material)
	{
		UInstancedStaticMeshComponent* Batch = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
		Batch->SetupAttachment(RootComponent);
		Batch->SetMobility(EComponentMobility::Static);
		Batch->SetStaticMesh(Mesh);
		Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Batch->SetCanEverAffectNavigation(false);
		Batch->SetCastShadow(false);
		Batch->SetMaterial(0, Material);
		Batch->AddInstances(Instances, false, false, false);
		Batch->RegisterComponent();
	};
	UStaticMesh* Cube = Pulse::Cube();
	AddBatch(Cube, Frames, Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.061f, 0.100f, 0.133f), 1, 0.31f));
	AddBatch(Cube, Panels, Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.25f, 0.34f, 0.40f), 1, 0.43f));
	AddBatch(Pulse::Cylinder(), CableRuns, Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.15f, 0.22f, 0.28f), 1, 0.35f));
	AddBatch(Cube, CoolSignals, Pulse::MakeMaterial(this, Pulse::Emissive(), FLinearColor(0.09f, 0.68f, 0.92f), 2.15f));
	AddBatch(Cube, WarmSignals, Pulse::MakeMaterial(this, Pulse::Emissive(), FLinearColor(0.95f, 0.38f, 0.065f), 2.0f));
}

void APulseArena::AddCombatFillLights()
{
	const auto AddFill = [this](const FVector& Position, FColor Color, float Candelas)
	{
		UPointLightComponent* Fill = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
		Fill->SetMobility(EComponentMobility::Movable);
		Fill->SetupAttachment(RootComponent);
		Fill->SetRelativeLocation(Position);
		Fill->SetUseInverseSquaredFalloff(true);
		Fill->SetIntensityUnits(ELightUnits::Candelas);
		Fill->SetIntensity(Candelas);
		Fill->SetLightColor(Color);
		Fill->SetAttenuationRadius(1950.0f);
		Fill->SetSourceRadius(78.0f);
		Fill->SetCastShadows(false);
		Fill->RegisterComponent();
	};

	// Overlapping pairs keep the floor and the relay alcoves lit between ceiling fixtures.
	for (const float X : {4930.0f, 6550.0f, 8250.0f})
	{
		for (const float Y : {-735.0f, 735.0f})
		{
			AddFill(FVector(X, Y, 550), FColor(206, 222, 255), 1950.0f);
		}
	}
	for (const float X : {9510.0f, 10600.0f, 11680.0f})
	{
		for (const float Y : {-725.0f, 725.0f})
		{
			AddFill(FVector(X, Y, 530), FColor(190, 206, 255), 1375.0f);
		}
	}
	AddFill(FVector(11565, 0, 515), FColor(212, 228, 255), 1250.0f);
}

void APulseArena::ApplyFinishes()
{
	constexpr int32 Count = static_cast<int32>(EFinish::Count);
	UMaterialInstanceDynamic* Palette[Count] = {
		Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.034f, 0.048f, 0.063f), 1, 0.28f),
		Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.14f, 0.21f, 0.27f), 1, 0.58f),
		Pulse::MakeMaterial(this, Pulse::Surface(), FLinearColor(0.105f, 0.145f, 0.176f), 1, 0.18f),
		Pulse::MakeMaterial(this, Pulse::Emissive(), FLinearColor(0.025f, 0.58f, 0.72f), 2.25f),
		Pulse::MakeMaterial(this, Pulse::Emissive(), FLinearColor(0.83f, 0.28f, 0.025f), 1.0f),
		Pulse::MakeMaterial(this, Pulse::Emissive(), FLinearColor(0.81f, 0.19f, 0.05f), 2.25f),
		Pulse::MakeMaterial(this, Pulse::Emissive(), FLinearColor(0.42f, 0.64f, 1.0f), 3.3f),
		Pulse::MakeMaterial(this, Pulse::Emissive(), FLinearColor(0.31f, 0.09f, 0.77f), 2.0f)
	};
	ExitMaterial = Palette[static_cast<int32>(EFinish::Exit)];
	for (int32 Index = 0; Index < Pieces.Num(); ++Index)
	{
		UStaticMeshComponent* Mesh = Pieces[Index];
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			Mesh->SetMaterial(Slot, Palette[static_cast<int32>(Finishes[Index])]);
		}
	}
	BossGateLightMaterial = Pulse::MakeMaterial(this, Pulse::Emissive(), FLinearColor(0.85f, 0.19f, 0.05f), 3.2f);
	for (UStaticMeshComponent* GateLight : BossGateLights)
	{
		GateLight->SetMaterial(0, BossGateLightMaterial);
	}
}

void APulseArena::OpenExit()
{
	ExitDoor->SetVisibility(false);
	ExitDoor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ExitMaterial->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.075f, 1, 0.55f));
	if (ExitSign)
	{
		ExitSign->SetText(FText::FromString(TEXT("OPEN")));
		ExitSign->SetTextRenderColor(FColor(80, 255, 184));
		ExitSign->SetRelativeLocation(FVector(4030, 0, 286));
	}
}

void APulseArena::ConsumeSupply()
{
	for (UStaticMeshComponent* Piece : SupplyPieces)
	{
		Piece->SetVisibility(false);
	}
}

void APulseArena::OpenBossGate()
{
	BossGate->SetVisibility(false);
	BossGate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BossGateLightMaterial->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.06f, 1.0f, 0.56f));
}

void APulseArena::SealBossGate()
{
	BossGate->SetVisibility(true);
	BossGate->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	BossGateLightMaterial->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.85f, 0.19f, 0.05f));
}

FVector APulseArena::GetExitPoint() const { return GetActorTransform().TransformPosition(ExitPoint); }
FVector APulseArena::GetSupplyPoint() const { return GetActorTransform().TransformPosition(SupplyPoint); }
FVector APulseArena::GetBossGatePoint() const { return GetActorTransform().TransformPosition(BossGatePoint); }
