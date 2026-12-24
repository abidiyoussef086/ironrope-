#pragma once

#include "GameFramework/GameModeBase.h"
#include "OpponentBrain.h"
#include "WrestlingMatch.h"

#include "MatchGameMode.generated.h"

class AArenaActor;
class AMatchCameraActor;
class AWrestlerActor;
class UArenaSoundComponent;
struct FPromotionDefinition;

enum class EMatchScreen : uint8
{
	ChoosePlayer,
	ChooseOpponent,
	Match,
};

/** Runs the match simulation at a fixed rate and passes its state and events to everything on screen. */
UCLASS(NotBlueprintable)
class AMatchGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMatchGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Accepts the highlighted wrestler, or restarts once a match is on. */
	void Confirm();
	void OpenWrestlerSelect();

	/** Returns to wrestler select, or quits when already there. */
	void GoBack();

	/** Switches wrestling company. During a match this restarts it under the new rules. */
	void NextPromotion();
	void CycleGraphicsQuality();
	void ToggleMute();

	EMatchScreen GetScreen() const { return Screen; }
	const Ironrope::FWrestlingMatch& GetMatch() const { return Match; }
	const FPromotionDefinition& GetPromotion() const;
	const AWrestlerActor* GetWrestler(int32 Fighter) const { return Wrestlers[Fighter]; }

	/** The latest short message, such as "REVERSAL!". Empty once it expires. */
	const FString& GetCallout() const { return Callout; }

private:
	static constexpr int32 PlayerFighter = 0;
	static constexpr int32 AiFighter = 1;

	/** Puts both wrestlers back in their corners under the current company's rules. */
	void ResetMatch();
	void StartMatch();

	/** Steps through the roster, skipping whoever is on the other side. */
	void ChangeWrestler(int32 Fighter, int32 Direction);
	void SpawnWrestler(int32 Fighter);
	void ReadSelectInput();
	void StepSimulation();
	void HandleCombatEvents();
	void HandleMatchEvents();
	void ShowCallout(const FString& Text, float Seconds);

	/** Impact feedback: a short freeze, camera shake and crowd reaction. */
	void PlayImpact(float FreezeSeconds, float Shake, float CrowdStrength);

	UPROPERTY()
	TObjectPtr<AArenaActor> Arena;

	UPROPERTY()
	TObjectPtr<AMatchCameraActor> Camera;

	UPROPERTY()
	TObjectPtr<AWrestlerActor> Wrestlers[Ironrope::NumFighters];

	UPROPERTY()
	TObjectPtr<UArenaSoundComponent> Sound;

	Ironrope::FWrestlingMatch Match;

	/** Initialized here because Unreal also generates a constructor that would otherwise skip it. */
	Ironrope::FOpponentBrain Opponent{ AiFighter, FPlatformTime::Cycles() };

	Ironrope::FFighter PreviousFighters[Ironrope::NumFighters];

	EMatchScreen Screen = EMatchScreen::ChoosePlayer;

	/** Roster position of each side's wrestler. */
	int32 RosterChoices[Ironrope::NumFighters] = { 0, 1 };

	/** The last left or right press in the menu, so holding the stick moves only once. */
	int32 MenuDirection = 0;
	bool bMuted = false;

	int32 PromotionIndex = 0;
	float UnsimulatedSeconds = 0.0f;
	float FreezeSecondsLeft = 0.0f;
	FString Callout;
	float CalloutSecondsLeft = 0.0f;
};
