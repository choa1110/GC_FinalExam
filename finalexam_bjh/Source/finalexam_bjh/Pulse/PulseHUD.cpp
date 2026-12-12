#include "PulseHUD.h"

#include "PulseBoss.h"
#include "PulseCharacter.h"
#include "PulseDrone.h"
#include "PulseGameMode.h"
#include "PulseSentry.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
	const FLinearColor Teal(0.25f, 0.90f, 0.98f);
	const FLinearColor White(0.88f, 0.95f, 1.00f);
	const FLinearColor Muted(0.55f, 0.68f, 0.76f);
	const FLinearColor Green(0.22f, 0.98f, 0.68f);
	const FLinearColor Amber(1.0f, 0.66f, 0.25f);
	const FLinearColor Alert(1.0f, 0.30f, 0.18f);
	const FLinearColor Back(0.016f, 0.035f, 0.049f, 0.87f);

	FString FormatTime(float Seconds)
	{
		const int32 Whole = FMath::FloorToInt(Seconds);
		return FString::Printf(TEXT("%02d:%02d"), Whole / 60, Whole % 60);
	}
}

void APulseHUD::DrawHUD()
{
	Super::DrawHUD();
	const APulseCharacter* Player = Cast<APulseCharacter>(GetOwningPawn());
	const APulseGameMode* Mode = GetWorld()->GetAuthGameMode<APulseGameMode>();
	if (!Canvas || !Player || !Mode)
	{
		return;
	}
	HudFont = GEngine->GetMediumFont();
	Scale = FMath::Min(Canvas->ClipX / 1280.0f, Canvas->ClipY / 720.0f);
	const float W = Canvas->ClipX / Scale;
	const float H = Canvas->ClipY / Scale;
	const float CX = W * 0.5f;
	const float CY = H * 0.5f;

	if (const float Impact = Player->GetDamageFlash(); Impact > 0.0f)
	{
		const FLinearColor Wash(0.60f, 0.02f, 0.006f, Impact * 0.19f);
		DrawRect(Wash, 0, 0, Canvas->ClipX, Canvas->ClipY);
		DrawRect(FLinearColor(1, 0.08f, 0.02f, Impact * 0.68f), 0, 0, Canvas->ClipX, 4 * Scale);
	}
	if (!Mode->IsActive())
	{
		if (Mode->ShouldShowResult())
		{
			DrawResult(*Player, *Mode, CX, CY);
		}
		return;
	}

	DrawWorldMarkers(*Player, *Mode);
	DrawCrosshair(*Player, CX, CY);

	Panel(32, 26, 276, 92, Teal);
	const EPulseMission Mission = Mode->GetMission();
	const bool bConduit = Mission == EPulseMission::Conduit || Mission == EPulseMission::ConduitOpen;
	const bool bGateOpen = Mission == EPulseMission::ExitOpen || Mission == EPulseMission::ConduitOpen;
	if (const APulseBoss* Boss = Mode->GetBoss())
	{
		Label(TEXT("03  /  WARDEN CORE"), 48, 36, 1.04f, White);
		Label(TEXT("DEFEAT WARDEN-07"), 48, 65, 0.66f, Teal);
		DrawBoss(*Boss, CX);
	}
	else
	{
		Label(bConduit ? TEXT("02  /  CONDUIT DECK") : TEXT("01  /  DRONE HANGAR"), 48, 36, 1.04f, White);
		const TCHAR* Objective = bConduit ? TEXT("CLEAR THE CONDUIT DECK") : TEXT("DISABLE THE DRONES");
		const TCHAR* GateObjective = bConduit ? TEXT("ENTER THE WARDEN CORE") : TEXT("ENTER THE CONDUIT DECK");
		Label(bGateOpen ? GateObjective : Objective, 48, 65, 0.66f, bGateOpen ? Green : Teal);
		const int32 Disabled = bConduit ? Mode->GetDisabledRelays() : Mode->GetDisabledDrones();
		const int32 Total = bConduit ? Mode->GetTotalRelays() : Mode->GetTotalDrones();
		Label(bConduit
			? FString::Printf(TEXT("SUBJECTS %d/%d   GUARDS %d"), Disabled, Total, Mode->GetRemainingSentries())
			: FString::Printf(TEXT("%02d / %02d"), Disabled, Total), 48, 86, bConduit ? 0.61f : 0.75f, White);
		if (Mission == EPulseMission::Conduit)
		{
			CenterLabel(TEXT("DISABLE THE SENTRIES TO RELEASE SHIELDED SUBJECTS"), CX, 32, 0.67f, White);
		}
	}
	Label(FormatTime(Mode->GetElapsed()), 236, 87, 0.70f, Muted);

	const float ShieldY = H - 96;
	Panel(32, ShieldY, 233, 65, Player->GetHealth() <= 32 ? Alert : Teal);
	Label(TEXT("SHIELD"), 48, ShieldY + 10, 0.64f, Muted);
	Label(FString::Printf(TEXT("%03d"), FMath::CeilToInt(Player->GetHealth())), 204, ShieldY + 9, 0.70f, White);
	const int32 ChargeBars = 10;
	const float Shield = Player->GetHealth() / APulseCharacter::MaxHealth;
	for (int32 Unit = 0; Unit < ChargeBars; ++Unit)
	{
		const float Fill = FMath::Clamp(Shield * ChargeBars - Unit, 0.0f, 1.0f);
		const float X = 49 + 20.0f * Unit;
		DrawRect(FLinearColor(0.12f, 0.20f, 0.25f), X * Scale, (ShieldY + 39) * Scale, 17 * Scale, 7 * Scale);
		DrawRect(Player->GetHealth() <= 32 ? Alert : Teal,
			X * Scale, (ShieldY + 39) * Scale, 17 * Fill * Scale, 7 * Scale);
	}

	const float AmmoX = W - 261;
	const float AmmoY = H - 151;
	const bool bSniper = Player->IsSniperEquipped();
	const bool bLowAmmo = Player->GetMagazine() <= (bSniper ? 1 : 4);
	Panel(AmmoX, AmmoY, 229, 119, bLowAmmo || bSniper ? Amber : Teal);
	Label(bSniper ? TEXT("02  /  PULSE SNIPER") : TEXT("01  /  PULSE CARBINE"), AmmoX + 17, AmmoY + 10,
		0.64f, bSniper ? Amber : Muted);
	Label(FString::Printf(TEXT("%02d"), Player->GetMagazine()), AmmoX + 16, AmmoY + 21, 1.88f,
		bLowAmmo ? Amber : White);
	Label(FString::Printf(TEXT("/ %03d"), Player->GetReserve()), AmmoX + 84, AmmoY + 43, 0.90f, Muted);
	const int32 RefilledRounds = Player->GetEmergencyRefill();
	if (RefilledRounds > 0)
	{
		Label(FString::Printf(TEXT("AUTO RESUPPLY  +%d"), RefilledRounds), AmmoX + 17, AmmoY + 72, 0.64f, Green);
	}
	else if (Player->IsReloading())
	{
		Label(TEXT("RECHARGING"), AmmoX + 17, AmmoY + 72, 0.64f, Teal);
	}
	else
	{
		Label(Player->IsDeepZoom() || bSniper ? TEXT("OPTIC  /  4X") : TEXT("R  RECHARGE"),
			AmmoX + 17, AmmoY + 72, 0.67f, Player->IsDeepZoom() ? Teal : Muted);
	}
	if (Player->IsReloading())
	{
		DrawRect(Teal, (AmmoX + 17) * Scale, (AmmoY + 91) * Scale,
			194 * Player->GetReloadProgress() * Scale, 2 * Scale);
	}
	Label(TEXT("1  CARBINE"), AmmoX + 17, AmmoY + 98, 0.58f, bSniper ? Muted : Teal);
	Label(TEXT("2  SNIPER"), AmmoX + 118, AmmoY + 98, 0.58f, bSniper ? Amber : Muted);

	if (Mission == EPulseMission::Active && Mode->GetElapsed() < 19.0f)
	{
		CenterLabel(TEXT("WASD  MOVE    /    RMB  AIM    /    WHEEL  ZOOM    /    LMB  FIRE"), CX, H - 55, 0.69f, White);
		CenterLabel(TEXT("SHIFT  CROUCH    /    LCTRL  SPRINT    /    SPACE  JUMP    /    R  RECHARGE    /    BACKSPACE  RESTART"), CX, H - 34, 0.62f, Muted);
	}
	if (Player->HasRecentShieldRestore())
	{
		CenterLabel(TEXT("SHIELD RESTORED"), CX, H - 112, 0.88f, Green);
	}
	else if (Mode->GetSupplyMessageTime() > 0.0f)
	{
		CenterLabel(TEXT("+40  /  ENERGY CELLS"), CX, H - 112, 0.88f, Green);
	}
}

void APulseHUD::Panel(float X, float Y, float Width, float Height, FLinearColor Accent)
{
	DrawRect(Back, X * Scale, Y * Scale, Width * Scale, Height * Scale);
	DrawRect(Accent, X * Scale, Y * Scale, 2.5f * Scale, Height * Scale);
	DrawRect(FLinearColor(Accent.R, Accent.G, Accent.B, 0.32f),
		X * Scale, (Y + Height) * Scale, Width * Scale, Scale);
}

void APulseHUD::Label(const FString& Text, float X, float Y, float Size, FLinearColor Color)
{
	DrawText(Text, Color, X * Scale, Y * Scale, HudFont, Size * Scale * 1.17f);
}

void APulseHUD::CenterLabel(const FString& Text, float X, float Y, float Size, FLinearColor Color)
{
	float PixelsX;
	float PixelsY;
	GetTextSize(Text, PixelsX, PixelsY, HudFont, Size * Scale * 1.17f);
	Label(Text, X - PixelsX / (2.0f * Scale), Y, Size, Color);
}

void APulseHUD::DrawCrosshair(const APulseCharacter& Player, float X, float Y)
{
	const auto Line = [this, X, Y](float AX, float AY, float BX, float BY, FLinearColor Color, float Thickness)
	{
		DrawLine((X + AX) * Scale, (Y + AY) * Scale, (X + BX) * Scale, (Y + BY) * Scale, Color, Thickness * Scale);
	};
	const FLinearColor GunColor = Player.IsReloading() ? Amber : White;
	if (Player.IsDeepZoom())
	{
		DrawScope(X, Y, GunColor);
	}
	else
	{
		const float Gap = FMath::Lerp(13.0f, 5.0f, Player.GetAimAlpha());
		for (float Sign : {-1.0f, 1.0f})
		{
			Line(Sign * Gap, 0, Sign * (Gap + 8), 0, GunColor, 1.3f);
			Line(0, Sign * Gap, 0, Sign * (Gap + 8), GunColor, 1.3f);
		}
	}
	DrawRect(Teal, (X - 1.1f) * Scale, (Y - 1.1f) * Scale, 2.2f * Scale, 2.2f * Scale);
	if (const float Marker = Player.GetHitMarker(); Marker > 0.0f)
	{
		const FLinearColor Flash(1.0f, 0.73f, 0.23f, Marker);
		for (float Side : {-1.0f, 1.0f})
		{
			for (float Height : {-1.0f, 1.0f})
			{
				Line(Side * 11, Height * 11, Side * 19, Height * 19, Flash, 2.2f);
			}
		}
	}
}

void APulseHUD::DrawScope(float X, float Y, FLinearColor Reticle)
{
	const float Radius = FMath::Min(X, Y) * 0.77f;
	const FLinearColor Shade(0.002f, 0.008f, 0.013f, 0.91f);
	const auto Mask = [this, Shade](float Left, float Top, float Width, float Height)
	{
		DrawRect(Shade, Left * Scale, Top * Scale, Width * Scale, Height * Scale);
	};
	Mask(0, 0, X * 2.0f, Y - Radius);
	Mask(0, Y + Radius, X * 2.0f, Y - Radius);
	const auto Line = [this, X, Y](float AX, float AY, float BX, float BY, FLinearColor Color, float Thickness)
	{
		DrawLine((X + AX) * Scale, (Y + AY) * Scale, (X + BX) * Scale, (Y + BY) * Scale, Color, Thickness * Scale);
	};

	// Horizontal strips cut the circular window out of the mask without a render target.
	constexpr int32 Bands = 128;
	for (int32 Index = 0; Index < Bands; ++Index)
	{
		const float Top = Radius * (2.0f * Index / Bands - 1.0f);
		const float Bottom = Radius * (2.0f * (Index + 1) / Bands - 1.0f);
		const float Mid = (Top + Bottom) * 0.5f;
		const float Half = FMath::Sqrt(FMath::Max(0.0f, FMath::Square(Radius) - FMath::Square(Mid)));
		Mask(0, Y + Top, X - Half, Bottom - Top);
		Mask(X + Half, Y + Top, X - Half, Bottom - Top);
	}
	constexpr int32 RimSegments = 72;
	for (int32 Index = 0; Index < RimSegments; ++Index)
	{
		const float A = UE_TWO_PI * Index / RimSegments;
		const float B = UE_TWO_PI * (Index + 1) / RimSegments;
		Line(Radius * FMath::Cos(A), Radius * FMath::Sin(A), Radius * FMath::Cos(B), Radius * FMath::Sin(B), Muted, 1.6f);
	}
	for (float Side : {-1.0f, 1.0f})
	{
		const FLinearColor Outline(0.005f, 0.012f, 0.018f, 0.95f);
		const float Outer = Radius * 0.89f;
		Line(Side * 5, 0, Side * Outer, 0, Outline, 3.0f);
		Line(0, Side * 5, 0, Side * Outer, Outline, 3.0f);
		Line(Side * 5, 0, Side * Outer, 0, Reticle, 1.25f);
		Line(0, Side * 5, 0, Side * Outer, Reticle, 1.25f);
		for (int32 Tick = 1; Tick <= 4; ++Tick)
		{
			const float Offset = Side * Radius * 0.105f * Tick;
			const float Size = Tick % 2 == 0 ? 7.0f : 4.0f;
			Line(Offset, -Size, Offset, Size, Reticle, 1.15f);
			Line(-Size, Offset, Size, Offset, Reticle, 1.15f);
		}
	}
	CenterLabel(TEXT("4X"), X, Y + Radius * 0.66f, 0.9f, Teal);
}

void APulseHUD::DrawBoss(const APulseBoss& Boss, float X)
{
	constexpr float Width = 370.0f;
	const FLinearColor Accent = Boss.IsOverclocked() ? Alert : Teal;
	Panel(X - Width * 0.5f, 26, Width, 60, Accent);
	CenterLabel(Boss.IsOverclocked() ? TEXT("WARDEN-07  /  PHASE 02") : TEXT("WARDEN-07  /  PHASE 01"),
		X, 34, 0.87f, White);
	DrawRect(FLinearColor(0.10f, 0.18f, 0.23f), (X - 168) * Scale, 68 * Scale, 336 * Scale, 6 * Scale);
	DrawRect(Accent, (X - 168) * Scale, 68 * Scale, 336 * Boss.GetHealthFraction() * Scale, 6 * Scale);
	const TCHAR* Prompt = TEXT("STRIKE ZONE  /  MOVE SIDEWAYS");
	FLinearColor PromptColor = Amber;
	switch (Boss.GetState())
	{
	case EPulseBossState::SweepWarning:
	case EPulseBossState::HighWarning:
	case EPulseBossState::GateWarning:
	case EPulseBossState::Sweeping:
		if (Boss.GetWaveType() == EPulseBossState::HighWarning)
		{
			Prompt = TEXT("HIGH BEAM  /  HOLD SHIFT TO DUCK");
			PromptColor = Alert;
		}
		else if (Boss.GetWaveType() == EPulseBossState::GateWarning)
		{
			Prompt = TEXT("SPLIT WALL  /  MOVE INTO THE GAP");
			PromptColor = Alert;
		}
		else
		{
			Prompt = Boss.IsOverclocked() ? TEXT("LOW WAVE  /  JUMP FIRST, THEN DUCK") : TEXT("LOW WAVE  /  SPACE TO JUMP");
		}
		break;
	case EPulseBossState::BurstWarning:
	case EPulseBossState::BurstStrike:
		Prompt = Boss.IsOverclocked() ? TEXT("CHAIN BURST  /  KEEP MOVING") : TEXT("PULSE BURST  /  RUN OUT OF THE VIOLET CIRCLE");
		break;
	case EPulseBossState::Vulnerable:
		Prompt = Boss.IsCoreOpen() ? TEXT("CHEST ARMOR OPEN  /  FIRE AT THE CORE") : TEXT("CHEST ARMOR OPENING");
		PromptColor = Teal;
		break;
	case EPulseBossState::LaserWarning:
	case EPulseBossState::LaserDescending:
	case EPulseBossState::LaserImpact:
		Prompt = TEXT("CEILING LASERS  /  KEEP CLEAR OF THE RED CIRCLES");
		PromptColor = Alert;
		break;
	case EPulseBossState::SummonWarning:
		Prompt = TEXT("REINFORCEMENTS INBOUND");
		break;
	case EPulseBossState::Summoned:
		Prompt = TEXT("ELIMINATE THE GUARDS OR SURVIVE THEIR ATTACK");
		break;
	case EPulseBossState::Rebooting:
		Prompt = TEXT("REBOOTING  /  PHASE 02");
		PromptColor = White;
		break;
	default:
		break;
	}
	CenterLabel(Prompt, X, 99, 0.79f, PromptColor);
	if (Boss.IsCrossfireActive())
	{
		Panel(X - 164, 126, 328, 28, Amber);
		CenterLabel(TEXT("SIDE LASERS  /  MOVE FORWARD OR BACK"), X, 131, 0.66f, Amber);
	}
}

void APulseHUD::DrawWorldMarkers(const APulseCharacter& Player, const APulseGameMode& Mode)
{
	APlayerController* Controller = GetOwningPlayerController();
	FVector View;
	FRotator ViewRotation;
	Controller->GetPlayerViewPoint(View, ViewRotation);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(PulseMarkers), false, &Player);
	const APulseBoss* Boss = Mode.GetBoss();
	if (Boss && Boss->IsCoreOpen())
	{
		FVector2D Point;
		if (Controller->ProjectWorldLocationToScreen(Boss->GetCoreLocation(), Point))
		{
			const float X = Point.X / Scale;
			const float Y = Point.Y / Scale;
			for (float Side : {-1.0f, 1.0f})
			{
				const float Edge = (X + Side * 18.0f) * Scale;
				DrawLine(Edge, (Y - 13.0f) * Scale, Edge, (Y + 13.0f) * Scale, Teal, 1.4f * Scale);
				DrawLine(Edge, (Y - 13.0f) * Scale, (X + Side * 12.0f) * Scale, (Y - 13.0f) * Scale, Teal, 1.4f * Scale);
				DrawLine(Edge, (Y + 13.0f) * Scale, (X + Side * 12.0f) * Scale, (Y + 13.0f) * Scale, Teal, 1.4f * Scale);
			}
		}
	}
	for (const APulseDrone* Drone : Mode.GetDrones())
	{
		if (!IsValid(Drone) || !Drone->IsActive())
		{
			continue;
		}
		FVector2D Screen;
		const FVector Anchor = Drone->GetHudAnchor();
		if (!Controller->ProjectWorldLocationToScreen(Anchor, Screen))
		{
			continue;
		}
		FHitResult Obstruction;
		if (GetWorld()->LineTraceSingleByChannel(Obstruction, View, Drone->GetActorLocation(), ECC_Visibility, Query)
			&& Obstruction.GetActor() != Drone)
		{
			continue;
		}
		const float X = Screen.X / Scale;
		const float Y = Screen.Y / Scale;
		const float Distance = FVector::Dist(View, Anchor);
		const float Width = FMath::GetMappedRangeValueClamped(FVector2D(600, 4900), FVector2D(50, 23), Distance);
		const FLinearColor Color = Drone->IsCharging() ? Alert : Amber;
		DrawRect(Back, (X - Width * 0.5f - 2) * Scale, Y * Scale, (Width + 4) * Scale, 6 * Scale);
		DrawRect(Color, (X - Width * 0.5f) * Scale, (Y + 2) * Scale, Width * Drone->GetHealthFraction() * Scale, 2 * Scale);
		if (Drone->IsCharging())
		{
			CenterLabel(TEXT("CHARGING"), X, Y - 19, 0.48f, Alert);
		}
	}

	const bool bShowReinforcements = Boss && Boss->GetState() == EPulseBossState::Summoned;
	const auto& GuardUnits = bShowReinforcements ? Boss->GetReinforcements() : Mode.GetSentries();
	for (const TWeakObjectPtr<APulseSentry>& Entry : GuardUnits)
	{
		const APulseSentry* Sentry = Entry.Get();
		if (!Sentry || !Sentry->IsAlive())
		{
			continue;
		}
		const FVector Anchor = Sentry->GetActorLocation() + FVector(0, 0, 110.0f);
		FVector2D Screen;
		FHitResult Obstruction;
		if (!Controller->ProjectWorldLocationToScreen(Anchor, Screen)
			|| (GetWorld()->LineTraceSingleByChannel(Obstruction, View, Sentry->GetActorLocation(), ECC_Visibility, Query)
				&& Obstruction.GetActor() != Sentry))
		{
			continue;
		}
		const float X = Screen.X / Scale;
		const float Y = Screen.Y / Scale;
		const FLinearColor Color = Sentry->IsWarning() ? Alert : (Sentry->IsBlade() ? FLinearColor(0.77f, 0.51f, 1.0f) : Teal);
		const TCHAR* Name = bShowReinforcements ? TEXT("REINFORCEMENT")
			: (Sentry->IsBlade() ? TEXT("BLADE SENTRY") : TEXT("BURST GUARD"));
		const TCHAR* Warning = Sentry->IsBlade() ? TEXT("LUNGE  /  SIDESTEP") : TEXT("BURST  /  TAKE COVER");
		CenterLabel(Sentry->IsWarning() ? Warning : Name, X, Y - 22.0f, 0.56f, Color);
		DrawRect(Back, (X - 26.0f) * Scale, Y * Scale, 52.0f * Scale, 5.0f * Scale);
		DrawRect(Color, (X - 24.0f) * Scale, (Y + 1.0f) * Scale, 48.0f * Scale * Sentry->GetHealthFraction(), 2.0f * Scale);
	}

	if (Mode.GetMission() == EPulseMission::ExitOpen || Mode.GetMission() == EPulseMission::ConduitOpen)
	{
		const bool bBossGate = Mode.GetMission() == EPulseMission::ConduitOpen;
		FVector2D Screen;
		const FVector Gate = bBossGate ? Mode.GetBossGatePoint() : Mode.GetExitPoint();
		if (Controller->ProjectWorldLocationToScreen(Gate + FVector(0, 0, 360), Screen))
		{
			CenterLabel(bBossGate ? TEXT("CORE ACCESS OPEN") : TEXT("CONDUIT ACCESS OPEN"),
				Screen.X / Scale, Screen.Y / Scale, 0.9f, Green);
		}
	}
}

void APulseHUD::DrawResult(const APulseCharacter& Player, const APulseGameMode& Mode, float X, float Y)
{
	const bool bSuccess = Mode.GetMission() == EPulseMission::Complete;
	const FLinearColor Accent = bSuccess ? Green : Alert;
	DrawRect(FLinearColor(0.007f, 0.02f, 0.033f, 0.72f), 0, 0, Canvas->ClipX, Canvas->ClipY);
	Panel(X - 249, Y - 122, 498, 246, Accent);
	CenterLabel(TEXT("SECTOR 07  /  MISSION REPORT"), X, Y - 99, 0.72f, Accent);
	CenterLabel(bSuccess ? TEXT("WARDEN-07 DEFEATED") : TEXT("SHIELD OFFLINE"), X, Y - 74, 1.8f, White);
	const int32 Accuracy = Player.GetShots() > 0 ? FMath::RoundToInt(Player.GetHits() * 100.0f / Player.GetShots()) : 0;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const float Column = X + (Index - 1) * 145;
		const FString Values[] = {
			FString::Printf(TEXT("%02d / %02d"), Mode.GetDisabledDrones(), Mode.GetTotalDrones()),
			FString::Printf(TEXT("%d%%"), Accuracy),
			FormatTime(Mode.GetElapsed())
		};
		const TCHAR* Titles[] = {TEXT("DRONES"), TEXT("ACCURACY"), TEXT("TIME")};
		CenterLabel(Titles[Index], Column, Y - 6, 0.61f, Muted);
		CenterLabel(Values[Index], Column, Y + 15, 1.06f, White);
	}
	CenterLabel(TEXT("BACKSPACE    RESTART MISSION"), X, Y + 80, 0.78f, Accent);
}
