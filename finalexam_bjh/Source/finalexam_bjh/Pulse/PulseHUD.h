#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "PulseHUD.generated.h"

class APulseCharacter;
class APulseBoss;
class APulseGameMode;
class UFont;

UCLASS()
class APulseHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void Panel(float X, float Y, float Width, float Height, FLinearColor Accent);
	void Label(const FString& Text, float X, float Y, float Size, FLinearColor Color);
	void CenterLabel(const FString& Text, float X, float Y, float Size, FLinearColor Color);
	void DrawCrosshair(const APulseCharacter& Player, float X, float Y);
	void DrawScope(float X, float Y, FLinearColor Reticle);
	void DrawBoss(const APulseBoss& Boss, float X);
	void DrawWorldMarkers(const APulseCharacter& Player, const APulseGameMode& Mode);
	void DrawResult(const APulseCharacter& Player, const APulseGameMode& Mode, float X, float Y);

	float Scale = 1.0f;
	UPROPERTY()
	TObjectPtr<UFont> HudFont;
};
