#include "Match/MatchGameMode.h"

#include "Arena/ArenaActor.h"
#include "Audio/ArenaSoundComponent.h"
#include "Audio/ArenaSynth.h"
#include "Engine/World.h"
#include "Fighter/WrestlerActor.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Match/MatchCameraActor.h"
#include "Match/MatchPlayerController.h"
#include "Promotion/PromotionSettings.h"
#include "UI/MatchHud.h"

DEFINE_LOG_CATEGORY_STATIC(LogIronrope, Log, All);

using namespace Ironrope;

namespace
{
	constexpr float TickSeconds = 1.0f / TicksPerSecond;

	/** After a long hitch, slow down rather than simulate a burst the player cannot react to. */
	constexpr float MaxSecondsPerFrame = 0.1f;
}

AMatchGameMode::AMatchGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PlayerControllerClass = AMatchPlayerController::StaticClass();
	HUDClass = AMatchHud::StaticClass();
	DefaultPawnClass = nullptr;
}

void AMatchGameMode::StartPlay()
{
	Super::StartPlay();

	UWorld* World = GetWorld();
	Arena = World->SpawnActor<AArenaActor>();
	Arena->Build();
	Camera = World->SpawnActor<AMatchCameraActor>();

	Sound = NewObject<UArenaSoundComponent>(this);
	Sound->RegisterComponent();
	Sound->Start();

	SpawnWrestler(PlayerFighter);
	SpawnWrestler(AiFighter);

	if (APlayerController* Player = World->GetFirstPlayerController())
	{
		Player->SetViewTarget(Camera);
	}
	ResetMatch();
}

const FPromotionDefinition& AMatchGameMode::GetPromotion() const
{
	static const FPromotionDefinition Fallback;
	const TArray<FPromotionDefinition>& Promotions = GetDefault<UPromotionSettings>()->Promotions;
	return Promotions.IsValidIndex(PromotionIndex) ? Promotions[PromotionIndex] : Fallback;
}

void AMatchGameMode::SpawnWrestler(int32 Fighter)
{
	static const FWrestlerDefinition Fallback;
	const TArray<FWrestlerDefinition>& Roster = GetDefault<URosterSettings>()->Wrestlers;
	const int32 Choice = RosterChoices[Fighter];

	FTransform Placement;
	if (AWrestlerActor* Old = Wrestlers[Fighter])
	{
		Placement = Old->GetActorTransform();
		Old->Destroy();
	}
	Wrestlers[Fighter] = GetWorld()->SpawnActor<AWrestlerActor>();
	Wrestlers[Fighter]->SetActorTransform(Placement);
	Wrestlers[Fighter]->Build(Roster.IsValidIndex(Choice) ? Roster[Choice] : Fallback);
}

void AMatchGameMode::ChangeWrestler(int32 Fighter, int32 Direction)
{
	const int32 NumWrestlers = GetDefault<URosterSettings>()->Wrestlers.Num();
	if (NumWrestlers < NumFighters)
	{
		return;
	}
	int32& Choice = RosterChoices[Fighter];
	do
	{
		Choice = (Choice + Direction + NumWrestlers) % NumWrestlers;
	} while (Choice == RosterChoices[1 - Fighter]);

	SpawnWrestler(Fighter);
	Sound->PlayCue(ESoundCue::MenuMove);
}

void AMatchGameMode::ResetMatch()
{
	const FPromotionDefinition& Promotion = GetPromotion();
	const std::array<FFighterStats, NumFighters> Stats = {
		Wrestlers[PlayerFighter]->GetDefinition().MakeStats(), Wrestlers[AiFighter]->GetDefinition().MakeStats() };
	if (Match.Start(Promotion.MakeRules(), Stats) != ERulesError::None)
	{
		UE_LOG(LogIronrope, Error, TEXT("'%s' has invalid match rules. Using the standard rules instead."), *Promotion.Name);
		(void)Match.Start(FMatchRules(), Stats);
	}

	for (int32 Fighter = 0; Fighter < NumFighters; ++Fighter)
	{
		PreviousFighters[Fighter] = Match.GetFighter(Fighter);
	}
	UnsimulatedSeconds = 0.0f;
	FreezeSecondsLeft = 0.0f;
	Callout.Reset();
	Arena->Dress(Promotion);
}

void AMatchGameMode::StartMatch()
{
	Screen = EMatchScreen::Match;
	ResetMatch();
	Sound->PlayCue(ESoundCue::Bell);
	Arena->Excite(0.6f);
	ShowCallout(GetPromotion().Name.ToUpper(), 2.5f);
}

void AMatchGameMode::OpenWrestlerSelect()
{
	Sound->PlayCue(ESoundCue::MenuMove);
	Screen = EMatchScreen::ChoosePlayer;
	ResetMatch();
}

void AMatchGameMode::GoBack()
{
	if (Screen == EMatchScreen::ChoosePlayer)
	{
		UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
		return;
	}
	OpenWrestlerSelect();
}

void AMatchGameMode::Confirm()
{
	if (Screen == EMatchScreen::ChoosePlayer)
	{
		Screen = EMatchScreen::ChooseOpponent;
		Sound->PlayCue(ESoundCue::MenuConfirm);
		return;
	}
	StartMatch();
}

void AMatchGameMode::NextPromotion()
{
	const int32 NumPromotions = GetDefault<UPromotionSettings>()->Promotions.Num();
	PromotionIndex = NumPromotions > 0 ? (PromotionIndex + 1) % NumPromotions : 0;
	if (Screen == EMatchScreen::Match)
	{
		StartMatch();
		return;
	}
	ResetMatch();
	Sound->PlayCue(ESoundCue::MenuMove);
}

void AMatchGameMode::ToggleMute()
{
	bMuted = !bMuted;
	Sound->SetVolumeMultiplier(bMuted ? 0.0f : 1.0f);
	ShowCallout(bMuted ? TEXT("SOUND OFF") : TEXT("SOUND ON"), 1.0f);
}

void AMatchGameMode::CycleGraphicsQuality()
{
	static const TCHAR* const LevelNames[] = { TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("EPIC"), TEXT("CINEMATIC") };
	constexpr int32 NumLevels = UE_ARRAY_COUNT(LevelNames);

	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	const int32 Level = (Settings->GetOverallScalabilityLevel() + 1) % NumLevels;
	Settings->SetOverallScalabilityLevel(Level);
	Settings->ApplyNonResolutionSettings();
	Settings->SaveSettings();
	ShowCallout(FString::Printf(TEXT("GRAPHICS: %s"), LevelNames[Level]), 1.5f);
}

void AMatchGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Arena)
	{
		return;
	}

	CalloutSecondsLeft -= DeltaSeconds;
	if (CalloutSecondsLeft <= 0.0f)
	{
		Callout.Reset();
	}

	Sound->SetExcitement(Arena->GetExcitement());

	if (Screen != EMatchScreen::Match)
	{
		ReadSelectInput();
	}
	if (Screen != EMatchScreen::Match)
	{
		for (int32 Fighter = 0; Fighter < NumFighters; ++Fighter)
		{
			// Turn both wrestlers toward the camera.
			FFighter Posed = Match.GetFighter(Fighter);
			Posed.Facing = { -1.0f, 0.0f };
			Wrestlers[Fighter]->Show(Posed, Posed, EHold::RearChoke, 1.0f, DeltaSeconds);
		}
		Camera->FrameLineup(Wrestlers[0]->GetActorLocation(), Wrestlers[1]->GetActorLocation(), DeltaSeconds);
		return;
	}

	// Presses made during an impact freeze stay queued in the controller.
	if (FreezeSecondsLeft > 0.0f)
	{
		FreezeSecondsLeft -= DeltaSeconds;
	}
	else
	{
		UnsimulatedSeconds += FMath::Min(DeltaSeconds, MaxSecondsPerFrame);
		while (UnsimulatedSeconds >= TickSeconds && FreezeSecondsLeft <= 0.0f)
		{
			UnsimulatedSeconds -= TickSeconds;
			StepSimulation();
		}
	}

	const float Alpha = FMath::Clamp(UnsimulatedSeconds / TickSeconds, 0.0f, 1.0f);
	const float AnimationSeconds = FreezeSecondsLeft > 0.0f ? 0.0f : DeltaSeconds;
	for (int32 Fighter = 0; Fighter < NumFighters; ++Fighter)
	{
		Wrestlers[Fighter]->Show(PreviousFighters[Fighter], Match.GetFighter(Fighter), Match.GetActiveHold(), Alpha, AnimationSeconds);
	}

	const EFighterState PlayerState = Match.GetFighter(PlayerFighter).State;
	const EFighterState AiState = Match.GetFighter(AiFighter).State;
	const bool bGroundwork = PlayerState == EFighterState::Pinning || PlayerState == EFighterState::ApplyingHold
		|| AiState == EFighterState::Pinning || AiState == EFighterState::ApplyingHold;
	const bool bFinished = Match.GetReferee().GetPhase() == EMatchPhase::Finished;
	Camera->Frame(Wrestlers[0]->GetActorLocation(), Wrestlers[1]->GetActorLocation(), bGroundwork || bFinished ? 1.0f : 0.0f, DeltaSeconds);
}

void AMatchGameMode::ReadSelectInput()
{
	AMatchPlayerController* Player = Cast<AMatchPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Player)
	{
		return;
	}

	const FFighterInput Input = Player->ConsumeTickInput();
	const int32 Direction = Input.Move.Y > 0.5f ? 1 : Input.Move.Y < -0.5f ? -1 : 0;
	if (Direction != 0 && Direction != MenuDirection)
	{
		ChangeWrestler(Screen == EMatchScreen::ChoosePlayer ? PlayerFighter : AiFighter, Direction);
	}
	MenuDirection = Direction;

	if (Input.bPin && Screen == EMatchScreen::ChooseOpponent)
	{
		OpenWrestlerSelect();
	}
	else if (Input.bGrapple)
	{
		Confirm();
	}
}

void AMatchGameMode::StepSimulation()
{
	for (int32 Fighter = 0; Fighter < NumFighters; ++Fighter)
	{
		PreviousFighters[Fighter] = Match.GetFighter(Fighter);
	}

	std::array<FFighterInput, NumFighters> Inputs;
	if (AMatchPlayerController* Player = Cast<AMatchPlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		Inputs[PlayerFighter] = Player->ConsumeTickInput();
	}
	Inputs[AiFighter] = Opponent.Think(Match);

	Match.Step(Inputs);
	HandleCombatEvents();
	HandleMatchEvents();
}

void AMatchGameMode::HandleCombatEvents()
{
	for (const FCombatEvent& Event : Match.TakeCombatEvents())
	{
		switch (Event.Type)
		{
		case ECombatEvent::StrikeLanded:
			Sound->PlayCue(ESoundCue::Strike);
			PlayImpact(0.05f, 3.0f, 0.15f);
			break;
		case ECombatEvent::ThrowLanded:
			Sound->PlayCue(ESoundCue::Throw);
			PlayImpact(0.10f, 11.0f, 0.6f);
			break;
		case ECombatEvent::Reversal:
			Sound->PlayCue(ESoundCue::Reversal);
			PlayImpact(0.08f, 4.0f, 0.5f);
			ShowCallout(TEXT("REVERSAL!"), 0.9f);
			break;
		case ECombatEvent::KnockedDown:
			Sound->PlayCue(ESoundCue::Knockdown);
			Arena->Excite(0.4f);
			break;
		case ECombatEvent::HoldEscaped:
			Arena->Excite(0.7f);
			ShowCallout(TEXT("ESCAPED!"), 0.9f);
			break;
		case ECombatEvent::Taunt:
			Arena->Excite(0.8f);
			break;
		case ECombatEvent::TooTired:
			if (Event.Fighter == PlayerFighter)
			{
				ShowCallout(TEXT("OUT OF STAMINA: HOLD SPACE"), 1.0f);
			}
			break;
		case ECombatEvent::HoldStarted:
			Sound->PlayCue(ESoundCue::HoldStart);
			break;
		}
	}
}

void AMatchGameMode::HandleMatchEvents()
{
	for (const FMatchEvent& Event : Match.TakeMatchEvents())
	{
		switch (Event.Type)
		{
		case EMatchEvent::PinCount:
			Sound->PlayCue(ESoundCue::PinCount);
			ShowCallout(FString::Printf(TEXT("%d!"), Event.Count), 0.9f);
			Arena->Excite(0.3f * Event.Count);
			break;
		case EMatchEvent::PinBroken:
			if (Event.PinBreak == EPinBreak::KickOut)
			{
				ShowCallout(TEXT("KICK OUT!"), 0.9f);
				PlayImpact(0.0f, 4.0f, 0.9f);
			}
			break;
		case EMatchEvent::RingOutCount:
			ShowCallout(FString::Printf(TEXT("RING OUT COUNT: %d"), Event.Count), 0.9f);
			break;
		case EMatchEvent::MatchEnded:
			Sound->PlayCue(ESoundCue::FinalBell);
			Arena->Excite(1.0f);
			break;
		default:
			break;
		}
	}
}

void AMatchGameMode::PlayImpact(float FreezeSeconds, float Shake, float CrowdStrength)
{
	FreezeSecondsLeft = FMath::Max(FreezeSecondsLeft, FreezeSeconds);
	Camera->Shake(Shake);
	Arena->Excite(CrowdStrength);
}

void AMatchGameMode::ShowCallout(const FString& Text, float Seconds)
{
	Callout = Text;
	CalloutSecondsLeft = Seconds;
}
