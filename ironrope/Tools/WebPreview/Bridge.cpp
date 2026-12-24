// Exposes the game's own rules, AI, poses and sounds to JavaScript.
// Nothing about the match is decided here; the web page only draws what this returns.
#include "Audio/ArenaSynth.h"
#include "Fighter/WrestlerPose.h"
#include "OpponentBrain.h"
#include "WrestlingMatch.h"

#include <algorithm>
#include <cmath>
#include <optional>

using namespace Ironrope;

#define WEB_EXPORT(Name) extern "C" __attribute__((export_name(#Name)))

namespace
{
	constexpr float Pi = 3.14159265f;
	constexpr float RingHeight = 100.0f;
	constexpr int32_t MaxEvents = 32;
	constexpr int32_t MaxAudioFrames = 4096;

	/** Position, height, yaw, then the pose exactly as WrestlerPose lays it out. */
	struct FDrawnFighter
	{
		float X = 0.0f;
		float Y = 0.0f;
		float Height = 0.0f;
		float Yaw = 0.0f;
		FWrestlerPose Pose;
	};
	static_assert(sizeof(FDrawnFighter) == 20 * sizeof(float));

	FWrestlingMatch Match;
	std::optional<FOpponentBrain> Opponent;
	std::array<FFighterStats, NumFighters> Stats;
	std::array<FFighter, NumFighters> Previous;
	std::array<FDrawnFighter, NumFighters> Drawn;
	std::array<int32_t, MaxEvents * 4> Events;
	float AnimationTime = 0.0f;

	std::optional<FArenaSynth> Synth;
	std::array<float, MaxAudioFrames * 2> Audio;

	/** The same arcs over the ropes as AWrestlerActor. */
	float GetHeight(const FFighter& Fighter)
	{
		const auto FloorHeight = [](bool bOutside) { return bOutside ? 0.0f : RingHeight; };
		const float Start = FloorHeight(Fighter.bOutside);
		if (Fighter.StateLength <= 0)
		{
			return Start;
		}
		const float Progress = std::min(1.0f, static_cast<float>(Fighter.StateTicks) / static_cast<float>(Fighter.StateLength));
		const float Arc = std::sin(Progress * Pi);
		if (Fighter.State == EFighterState::Climbing)
		{
			return Start + (FloorHeight(!Fighter.bOutside) - Start) * Progress + Arc * 60.0f;
		}
		if (Fighter.State == EFighterState::BeingThrown)
		{
			const bool bPastRopes = std::abs(Fighter.MoveTo.X) > RingHalfSize || std::abs(Fighter.MoveTo.Y) > RingHalfSize;
			return Start + (FloorHeight(Fighter.bOutside || bPastRopes) - Start) * Progress + Arc * 110.0f;
		}
		return Start;
	}

	void Show(int32_t Index, const FFighter& Before, const FFighter& Now, float Alpha, float DeltaSeconds)
	{
		FDrawnFighter& Out = Drawn[Index];
		const FVec2 Position = Before.Position + (Now.Position - Before.Position) * Alpha;
		Out.X = Position.X;
		Out.Y = Position.Y;
		Out.Height = GetHeight(Before) + (GetHeight(Now) - GetHeight(Before)) * Alpha;
		const float Turn = std::remainder(std::atan2(Now.Facing.Y, Now.Facing.X) - Out.Yaw, 2.0f * Pi);
		Out.Yaw += Turn * std::min(1.0f, DeltaSeconds * 14.0f);
		const float MoveSpeed = (Now.Position - Before.Position).Length() * TicksPerSecond;
		Out.Pose.BlendToward(GetWrestlerPose(Now, Match.GetActiveHold(), AnimationTime, MoveSpeed), std::min(1.0f, DeltaSeconds * 20.0f));
	}
}

WEB_EXPORT(setStats) void SetStats(int32_t Fighter, float Speed, float Power, float Endurance)
{
	Stats[Fighter] = { Speed, Power, Endurance };
}

/** Returns 0 when the rules are valid. */
WEB_EXPORT(startMatch) int32_t StartMatch(uint32_t Seed, int32_t bRingOut, int32_t RingOutCount, int32_t bFallsAnywhere, int32_t TimeLimitMinutes)
{
	FMatchRules Rules;
	Rules.bRingOutEnabled = bRingOut != 0;
	Rules.RingOutCountTarget = RingOutCount;
	Rules.bPinsAllowedOutside = bFallsAnywhere != 0;
	Rules.TimeLimitTicks = TimeLimitMinutes * 60 * TicksPerSecond;
	const ERulesError Error = Match.Start(Rules, Stats);
	Opponent.emplace(1, Seed);
	for (int32_t Fighter = 0; Fighter < NumFighters; ++Fighter)
	{
		Previous[Fighter] = Match.GetFighter(Fighter);
	}
	return static_cast<int32_t>(Error);
}

/** Buttons are bits: run, breathe, attack, grapple, taunt, run pressed, pin, breathe pressed. Returns the number of events. */
WEB_EXPORT(step) int32_t Step(float MoveX, float MoveY, uint32_t Buttons)
{
	for (int32_t Fighter = 0; Fighter < NumFighters; ++Fighter)
	{
		Previous[Fighter] = Match.GetFighter(Fighter);
	}

	const auto IsDown = [Buttons](uint32_t Bit) { return (Buttons >> Bit & 1u) != 0; };
	FFighterInput Input;
	Input.Move = { MoveX, MoveY };
	Input.bRun = IsDown(0);
	Input.bBreathe = IsDown(1);
	Input.bAttack = IsDown(2);
	Input.bGrapple = IsDown(3);
	Input.bTaunt = IsDown(4);
	Input.bRunPressed = IsDown(5);
	Input.bPin = IsDown(6);
	Input.bBreathePressed = IsDown(7);
	Match.Step({ Input, Opponent->Think(Match) });

	int32_t Count = 0;
	const auto Add = [&Count](int32_t Kind, int32_t Type, int32_t Fighter, int32_t Value)
	{
		if (Count < MaxEvents)
		{
			const std::array<int32_t, 4> Event = { Kind, Type, Fighter, Value };
			std::copy(Event.begin(), Event.end(), Events.begin() + Count * 4);
			++Count;
		}
	};
	for (const FCombatEvent& Event : Match.TakeCombatEvents())
	{
		Add(0, static_cast<int32_t>(Event.Type), Event.Fighter, 0);
	}
	for (const FMatchEvent& Event : Match.TakeMatchEvents())
	{
		Add(1, static_cast<int32_t>(Event.Type), Event.Fighter, Event.Type == EMatchEvent::PinBroken ? static_cast<int32_t>(Event.PinBreak) : Event.Count);
	}
	return Count;
}

WEB_EXPORT(events) const int32_t* GetEvents() { return Events.data(); }

/** Fills the drawn fighters. In a lineup both face the camera instead of each other. */
WEB_EXPORT(draw) const float* Draw(float Alpha, float DeltaSeconds, int32_t bLineup)
{
	AnimationTime += DeltaSeconds;
	for (int32_t Index = 0; Index < NumFighters; ++Index)
	{
		FFighter Now = Match.GetFighter(Index);
		if (bLineup)
		{
			Now.Facing = { -1.0f, 0.0f };
		}
		Show(Index, bLineup ? Now : Previous[Index], Now, Alpha, DeltaSeconds);
	}
	return &Drawn[0].X;
}

WEB_EXPORT(health) float GetHealth(int32_t Fighter) { return Match.GetFighter(Fighter).Health / MaxHealth; }
WEB_EXPORT(stamina) float GetStamina(int32_t Fighter) { return Match.GetFighter(Fighter).Stamina / MaxStamina; }
WEB_EXPORT(state) int32_t GetState(int32_t Fighter) { return static_cast<int32_t>(Match.GetFighter(Fighter).State); }
WEB_EXPORT(firedUp) int32_t IsFiredUp(int32_t Fighter) { return Match.GetFighter(Fighter).FiredUpTicksLeft > 0; }
WEB_EXPORT(canCover) int32_t CanCover() { return Match.CanCoverOpponent(0); }
WEB_EXPORT(hold) int32_t GetHold() { return static_cast<int32_t>(Match.GetActiveHold()); }
WEB_EXPORT(holdTension) float GetHoldTension() { return Match.GetHoldTension(); }
WEB_EXPORT(kickOut) float GetKickOut() { return Match.GetKickOutProgress(); }
WEB_EXPORT(ticks) int32_t GetTicks() { return Match.GetReferee().GetElapsedTicks(); }
WEB_EXPORT(finished) int32_t IsFinished() { return Match.GetReferee().GetPhase() == EMatchPhase::Finished; }
WEB_EXPORT(finish) int32_t GetFinish() { return static_cast<int32_t>(Match.GetReferee().GetResult().Finish); }
WEB_EXPORT(winner) int32_t GetWinner() { return Match.GetReferee().GetResult().Winner; }

WEB_EXPORT(audioStart) void AudioStart(float SampleRate) { Synth.emplace(SampleRate); }
WEB_EXPORT(audioCue) void AudioCue(int32_t Cue) { Synth->Play(static_cast<ESoundCue>(Cue)); }
WEB_EXPORT(audioRender) const float* AudioRender(int32_t NumFrames, float Excitement)
{
	Synth->SetExcitement(Excitement);
	Synth->Render(Audio.data(), std::min(NumFrames, MaxAudioFrames));
	return Audio.data();
}
