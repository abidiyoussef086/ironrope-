#pragma once

#include "MatchReferee.h"

#include <array>
#include <cstdint>
#include <vector>

namespace Ironrope
{
	/** Position on the arena floor plan, in centimeters. The ring center is the origin. */
	struct FVec2
	{
		float X = 0.0f;
		float Y = 0.0f;

		friend FVec2 operator+(FVec2 A, FVec2 B) { return { A.X + B.X, A.Y + B.Y }; }
		friend FVec2 operator-(FVec2 A, FVec2 B) { return { A.X - B.X, A.Y - B.Y }; }
		friend FVec2 operator*(FVec2 A, float Scale) { return { A.X * Scale, A.Y * Scale }; }

		MATCHCORE_API float Length() const;

		/** Zero stays zero. */
		MATCHCORE_API FVec2 Normalized() const;
	};

	inline constexpr float RingHalfSize = 300.0f;
	inline constexpr float ArenaHalfSize = 640.0f;
	inline constexpr float FighterRadius = 35.0f;
	inline constexpr float MaxHealth = 100.0f;
	inline constexpr float MaxStamina = 100.0f;

	/**
	 * One fighter's controls for one tick. The four move buttons keep their keyboard names because
	 * their meaning depends on context: a strike while standing, a hold over a downed opponent.
	 */
	struct FFighterInput
	{
		FVec2 Move{};

		/** Held this tick. */
		bool bRun = false;
		bool bBreathe = false;

		/** True only on the tick the button went down. */
		bool bAttack = false;
		bool bGrapple = false;
		bool bTaunt = false;
		bool bRunPressed = false;
		bool bPin = false;
		bool bBreathePressed = false;
	};

	enum class EFighterState : uint8_t
	{
		Free,
		Striking,
		Grappling,
		Throwing,
		BeingThrown,
		Staggered,
		Down,
		GettingUp,
		Taunting,
		Breathing,
		Climbing,
		Pinning,
		Pinned,
		ApplyingHold,
		InHold,
		Celebrating,
	};

	enum class EHold : uint8_t
	{
		RearChoke,
		ArmBar,
		LegLock,
		BackStretch,
		Count,
	};

	struct FHoldTuning
	{
		/** How fast the hold tightens, per tick. */
		float Pressure;
		float DamagePerTick;
		float StaminaDrainPerTick;
		float StaminaCost;
	};

	[[nodiscard]] MATCHCORE_API const FHoldTuning& GetHoldTuning(EHold Hold);

	enum class ECombatEvent : uint8_t
	{
		StrikeLanded,
		ThrowLanded,
		Reversal,
		KnockedDown,
		HoldStarted,
		HoldEscaped,
		Taunt,
		TooTired,
	};

	struct FCombatEvent
	{
		ECombatEvent Type = ECombatEvent::StrikeLanded;

		/** Whoever caused the event. For KnockedDown and TooTired, whoever it happened to. */
		int32_t Fighter = NoFighter;
	};

	/** What makes wrestlers play differently. 1 is average; small changes matter, so stay within 0.8 to 1.2. */
	struct FFighterStats
	{
		/** Walking and running speed. */
		float Speed = 1.0f;

		/** Damage of every attack and hold. */
		float Power = 1.0f;

		/** How fast stamina comes back. */
		float Endurance = 1.0f;
	};

	struct FFighter
	{
		FFighterStats Stats;

		FVec2 Position;

		/** Unit vector. */
		FVec2 Facing{ 1.0f, 0.0f };
		float Health = MaxHealth;
		float Stamina = MaxStamina;
		EFighterState State = EFighterState::Free;
		int32_t StateTicks = 0;

		/** How long the current state lasts. 0 for states ended by something else. */
		int32_t StateLength = 0;
		bool bOutside = false;
		bool bRunning = false;

		/** Decided when the strike starts, so releasing run mid-swing changes nothing. */
		bool bRunningStrike = false;

		/** Consecutive strikes landed; the third knocks the opponent down. */
		int32_t ComboHits = 0;
		int32_t ComboTicksLeft = 0;

		/** A taunt powers up the next attack that lands. */
		int32_t FiredUpTicksLeft = 0;

		/** Ticks spent pushing against the ropes or the ring edge. */
		int32_t EdgePushTicks = 0;
		/** Move buttons pressed while busy, used if the fighter is free again in time. */
		FFighterInput Buffered;
		int32_t BufferTicksLeft = 0;

		FVec2 MoveFrom;
		FVec2 MoveTo;
	};

	/**
	 * A complete singles match without graphics: movement, combat, pins, holds and results.
	 *
	 * Both fighters are always resolved from the same starting state, so player order gives
	 * no advantage. Unreal reads the state after each Step() and draws it.
	 */
	class FWrestlingMatch
	{
	public:
		[[nodiscard]] MATCHCORE_API ERulesError Start(const FMatchRules& Rules, const std::array<FFighterStats, NumFighters>& Stats = {});
		MATCHCORE_API void Step(const std::array<FFighterInput, NumFighters>& Inputs);

		const FFighter& GetFighter(int32_t Fighter) const { return Fighters[Fighter]; }
		const FMatchReferee& GetReferee() const { return Referee; }

		/** 0 to 1. The defender taps at 1 and escapes at 0. */
		float GetHoldTension() const { return HoldTension; }
		EHold GetActiveHold() const { return ActiveHold; }

		/** 0 to 1. The pinned fighter kicks out at 1. */
		[[nodiscard]] MATCHCORE_API float GetKickOutProgress() const;

		/** Whether this fighter can pin or put a hold on the downed opponent right now. */
		[[nodiscard]] MATCHCORE_API bool CanCoverOpponent(int32_t Fighter) const;

		[[nodiscard]] MATCHCORE_API std::vector<FCombatEvent> TakeCombatEvents();
		[[nodiscard]] MATCHCORE_API std::vector<FMatchEvent> TakeMatchEvents();

	private:
		void SetState(int32_t Fighter, EFighterState State, int32_t Length = 0);
		bool SpendStamina(int32_t Fighter, float Cost);
		float ConsumeDamageBonus(int32_t Fighter);

		void AdvanceState(int32_t Fighter, const FFighterInput& Input);
		void BufferButtons(int32_t Fighter, const FFighterInput& Input);
		void StepFree(int32_t Fighter, const FFighterInput& Input);
		bool TryGroundAction(int32_t Fighter, const FFighterInput& Input);
		void MoveFighter(int32_t Fighter, const FFighterInput& Input);
		void StepEdge(int32_t Fighter, FVec2 Direction);
		void ConstrainToZone(int32_t Fighter);
		void SeparateFighters();

		bool IsHitLanding(int32_t Fighter) const;
		bool IsTimedReversal(int32_t Defender) const;
		void ResolveHits();
		void ApplyHit(int32_t Attacker);
		void KnockDown(int32_t Fighter);
		void LandThrow(int32_t Attacker);

		void StepPin(const FFighterInput& DefenderInput);
		void StepHold(const FFighterInput& DefenderInput);
		void ReleaseGroundwork(int32_t Attacker);
		int32_t PressesToKickOut(int32_t Defender) const;

		FMatchReferee Referee;
		std::array<FFighter, NumFighters> Fighters;
		EHold ActiveHold = EHold::RearChoke;
		float HoldTension = 0.0f;
		int32_t KickOutPresses = 0;
		std::vector<FCombatEvent> CombatEvents;
	};
}
