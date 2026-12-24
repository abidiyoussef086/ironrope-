#pragma once

#include "GameFramework/HUD.h"

#include "MatchHud.generated.h"

class AMatchGameMode;

/** Prototype HUD drawn in code. Shows match state and changes nothing. */
UCLASS(NotBlueprintable)
class AMatchHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawSelect(const AMatchGameMode& Match);
	void DrawFighterPanel(const AMatchGameMode& Match, int32 Fighter);
	void DrawBar(float X, float Y, float Width, float Height, float Fill, const FLinearColor& Color, bool bFillFromRight);
	void DrawCentered(const FString& Text, float Y, float TextScale, const FLinearColor& Color);
	void DrawGroundwork(const AMatchGameMode& Match);
	void DrawResult(const AMatchGameMode& Match);
	void DrawControls(const AMatchGameMode& Match);

	/** Layout is written for 1080p and scaled to the real screen height. */
	float Px = 1.0f;
};
