#include "UI/MatchHud.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Fighter/WrestlerActor.h"
#include "Match/MatchGameMode.h"
#include "Promotion/PromotionSettings.h"

using namespace Ironrope;

namespace
{
	const FLinearColor Panel(0.01f, 0.01f, 0.015f, 0.72f);
	const FLinearColor Trough(0.05f, 0.05f, 0.06f, 0.9f);
	const FLinearColor HealthColor(0.85f, 0.16f, 0.08f);
	const FLinearColor StaminaPurple(0.42f, 0.08f, 0.95f);
	const FLinearColor Gold(1.0f, 0.62f, 0.10f);
	const FLinearColor Dim(0.65f, 0.65f, 0.70f);

	const TCHAR* GetHoldName(EHold Hold)
	{
		switch (Hold)
		{
		case EHold::RearChoke: return TEXT("UNDERTOW CHOKE");
		case EHold::ArmBar: return TEXT("CROSSBAR ARMLOCK");
		case EHold::LegLock: return TEXT("ANCHOR LEGLOCK");
		default: return TEXT("HIGH TIDE STRETCH");
		}
	}

	const TCHAR* GetFinishText(EFinish Finish)
	{
		switch (Finish)
		{
		case EFinish::Pinfall: return TEXT("BY PINFALL");
		case EFinish::Submission: return TEXT("BY SUBMISSION");
		case EFinish::RingOut: return TEXT("BY RING OUT");
		case EFinish::DoubleRingOut: return TEXT("DOUBLE RING OUT");
		case EFinish::TimeLimit: return TEXT("TIME LIMIT REACHED");
		default: return TEXT("");
		}
	}

	FString FormatTime(int32 Ticks)
	{
		const int32 Seconds = Ticks / TicksPerSecond;
		return FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60);
	}
}

void AMatchHud::DrawHUD()
{
	Super::DrawHUD();

	const AMatchGameMode* Match = GetWorld()->GetAuthGameMode<AMatchGameMode>();
	if (!Canvas || !Match || !Match->GetWrestler(0) || !Match->GetWrestler(1))
	{
		return;
	}
	Px = Canvas->SizeY / 1080.0f;

	if (Match->GetScreen() != EMatchScreen::Match)
	{
		DrawSelect(*Match);
		return;
	}

	DrawFighterPanel(*Match, 0);
	DrawFighterPanel(*Match, 1);
	DrawCentered(FormatTime(Match->GetMatch().GetReferee().GetElapsedTicks()), 40.0f, 1.6f, FLinearColor::White);
	DrawCentered(Match->GetPromotion().Name.ToUpper(), 84.0f, 0.8f, Match->GetPromotion().AccentColor);

	if (Match->GetMatch().GetReferee().GetPhase() == EMatchPhase::Finished)
	{
		DrawResult(*Match);
		return;
	}
	DrawGroundwork(*Match);
	DrawCentered(Match->GetCallout(), 235.0f, 2.6f, Gold);
	DrawControls(*Match);
}

void AMatchHud::DrawSelect(const AMatchGameMode& Match)
{
	const bool bChoosingPlayer = Match.GetScreen() == EMatchScreen::ChoosePlayer;
	const FPromotionDefinition& Promotion = Match.GetPromotion();
	DrawCentered(Promotion.Name.ToUpper(), 44.0f, 1.5f, Promotion.AccentColor);
	DrawCentered(Promotion.Venue, 100.0f, 0.8f, Dim);
	DrawCentered(bChoosingPlayer ? TEXT("CHOOSE YOUR WRESTLER") : TEXT("CHOOSE YOUR OPPONENT"), 150.0f, 2.2f, Gold);
	DrawCentered(Match.GetCallout(), 235.0f, 1.2f, FLinearColor::White);

	constexpr float CardWidth = 700.0f;
	constexpr float CardTop = 868.0f;
	constexpr float CardHeight = 124.0f;
	for (int32 Fighter = 0; Fighter < NumFighters; ++Fighter)
	{
		const FWrestlerDefinition& Wrestler = Match.GetWrestler(Fighter)->GetDefinition();
		const bool bActive = (Fighter == 0) == bChoosingPlayer;
		const float X = Canvas->SizeX / Px * 0.5f + (Fighter == 0 ? -40.0f - CardWidth : 40.0f);
		UFont* Font = GEngine->GetLargeFont();

		DrawRect(Panel, X * Px, CardTop * Px, CardWidth * Px, CardHeight * Px);
		DrawRect(bActive ? Gold : Wrestler.TrimColor, X * Px, CardTop * Px, CardWidth * Px, (bActive ? 8.0f : 3.0f) * Px);
		DrawText(bActive ? FString::Printf(TEXT("<  %s  >"), *Wrestler.Name) : Wrestler.Name, bActive ? FLinearColor::White : Dim,
			(X + 24.0f) * Px, (CardTop + 26.0f) * Px, Font, 1.8f * Px);
		DrawText(Wrestler.Style, Dim, (X + 24.0f) * Px, (CardTop + 72.0f) * Px, Font, 1.2f * Px);

		const TPair<const TCHAR*, float> Stats[] = { { TEXT("SPEED"), Wrestler.Speed }, { TEXT("POWER"), Wrestler.Power }, { TEXT("ENDURANCE"), Wrestler.Endurance } };
		float Y = CardTop + 20.0f;
		for (const TPair<const TCHAR*, float>& Stat : Stats)
		{
			DrawText(Stat.Key, FLinearColor::White, (X + 350.0f) * Px, Y * Px, Font, 1.1f * Px);
			// Stats run from 0.8 to 1.2. The lowest still shows a little bar.
			DrawBar(X + 500.0f, Y + 4.0f, CardWidth - 524.0f, 16.0f, (Stat.Value - 0.75f) / 0.45f, StaminaPurple, false);
			Y += 32.0f;
		}
	}
	DrawCentered(bChoosingPlayer
		? TEXT("LEFT / RIGHT CHANGE    ENTER OR S CONFIRM    TAB COMPANY    G GRAPHICS    M MUTE    ESC QUIT")
		: TEXT("LEFT / RIGHT CHANGE    ENTER OR S START MATCH    X BACK    TAB COMPANY"), 1015.0f, 0.8f, Dim);
}

void AMatchHud::DrawBar(float X, float Y, float Width, float Height, float Fill, const FLinearColor& Color, bool bFillFromRight)
{
	DrawRect(Trough, X * Px, Y * Px, Width * Px, Height * Px);
	const float Filled = Width * FMath::Clamp(Fill, 0.0f, 1.0f);
	DrawRect(Color, (bFillFromRight ? X + Width - Filled : X) * Px, Y * Px, Filled * Px, Height * Px);
}

void AMatchHud::DrawCentered(const FString& Text, float Y, float TextScale, const FLinearColor& Color)
{
	if (Text.IsEmpty())
	{
		return;
	}
	UFont* Font = GEngine->GetLargeFont();
	const float Scale = TextScale * Px * 1.5f;
	float Width = 0.0f;
	float Height = 0.0f;
	GetTextSize(Text, Width, Height, Font, Scale);
	const float X = (Canvas->SizeX - Width) * 0.5f;
	DrawText(Text, FLinearColor(0.0f, 0.0f, 0.0f, 0.8f), X + 3.0f * Px, Y * Px + 3.0f * Px, Font, Scale);
	DrawText(Text, Color, X, Y * Px, Font, Scale);
}

void AMatchHud::DrawFighterPanel(const AMatchGameMode& Match, int32 Fighter)
{
	constexpr float PanelWidth = 560.0f;
	constexpr float Margin = 48.0f;
	const bool bRightSide = Fighter == 1;
	const float ScreenWidth = Canvas->SizeX / Px;
	const float X = bRightSide ? ScreenWidth - Margin - PanelWidth : Margin;
	const FFighter& State = Match.GetMatch().GetFighter(Fighter);
	const FWrestlerDefinition& Look = Match.GetWrestler(Fighter)->GetDefinition();

	DrawRect(Panel, X * Px, 36.0f * Px, PanelWidth * Px, 112.0f * Px);
	DrawRect(Look.TrimColor, (bRightSide ? X + PanelWidth - 6.0f : X) * Px, 36.0f * Px, 6.0f * Px, 112.0f * Px);
	DrawText(Look.Name, FLinearColor::White, (X + 24.0f) * Px, 44.0f * Px, GEngine->GetLargeFont(), 1.6f * Px);
	if (State.FiredUpTicksLeft > 0)
	{
		DrawText(TEXT("FIRED UP"), Gold, (X + PanelWidth - 150.0f) * Px, 48.0f * Px, GEngine->GetLargeFont(), 1.2f * Px);
	}
	DrawBar(X + 24.0f, 84.0f, PanelWidth - 48.0f, 22.0f, State.Health / MaxHealth, HealthColor, bRightSide);
	DrawBar(X + 24.0f, 114.0f, PanelWidth - 48.0f, 18.0f, State.Stamina / MaxStamina, StaminaPurple, bRightSide);
}

void AMatchHud::DrawGroundwork(const AMatchGameMode& Match)
{
	const FWrestlingMatch& State = Match.GetMatch();
	const float BarX = Canvas->SizeX / Px * 0.5f - 300.0f;

	for (int32 Fighter = 0; Fighter < NumFighters; ++Fighter)
	{
		const bool bIsPlayer = Fighter == 0;
		const EFighterState FighterState = State.GetFighter(Fighter).State;
		if (FighterState == EFighterState::Pinned)
		{
			DrawCentered(bIsPlayer ? TEXT("TAP SPACE TO KICK OUT") : TEXT("KICK OUT"), 815.0f, 1.0f, FLinearColor::White);
			DrawBar(BarX, 860.0f, 600.0f, 26.0f, State.GetKickOutProgress(), StaminaPurple, false);
		}
		else if (FighterState == EFighterState::InHold)
		{
			DrawCentered(GetHoldName(State.GetActiveHold()), 760.0f, 1.3f, Gold);
			DrawCentered(bIsPlayer ? TEXT("TAP SPACE TO ESCAPE") : TEXT("FULL BAR = TAP OUT"), 815.0f, 1.0f, FLinearColor::White);
			DrawBar(BarX, 860.0f, 600.0f, 26.0f, State.GetHoldTension(), HealthColor, false);
		}
	}
}

void AMatchHud::DrawResult(const AMatchGameMode& Match)
{
	const FMatchResult& Result = Match.GetMatch().GetReferee().GetResult();
	DrawRect(Panel, 0.0f, 330.0f * Px, Canvas->SizeX, 360.0f * Px);

	const bool bDraw = Result.Winner == NoFighter;
	DrawCentered(bDraw ? FString(TEXT("DRAW")) : Match.GetWrestler(Result.Winner)->GetDefinition().Name + TEXT(" WINS"), 370.0f, 3.2f, Gold);
	DrawCentered(FString::Printf(TEXT("%s   %s"), GetFinishText(Result.Finish), *FormatTime(Result.DurationTicks)), 490.0f, 1.4f, FLinearColor::White);
	DrawCentered(Match.GetPromotion().Venue, 555.0f, 1.0f, Match.GetPromotion().AccentColor);
	DrawCentered(TEXT("ENTER: REMATCH     BACKSPACE: CHANGE WRESTLERS     TAB: NEXT COMPANY"), 625.0f, 1.0f, Dim);
}

void AMatchHud::DrawControls(const AMatchGameMode& Match)
{
	const bool bCanCover = Match.GetMatch().CanCoverOpponent(0);
	const FString Hint = bCanCover
		? TEXT("X PIN    S CHOKE    A ARMLOCK    Z LEGLOCK    T STRETCH")
		: TEXT("ARROWS MOVE    Z RUN    A ATTACK    S GRAPPLE / REVERSE    T TAUNT    SPACE STAMINA    BACKSPACE WRESTLER SELECT    M MUTE");
	DrawCentered(Hint, 1015.0f, bCanCover ? 1.1f : 0.7f, bCanCover ? Gold : Dim);
}
