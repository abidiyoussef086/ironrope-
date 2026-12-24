#pragma once

#include "MatchRules.h"

#include <array>
#include <cstdint>
#include <vector>

namespace Ironrope
{
	inline constexpr int32_t NoFighter = -1;

	/** The other fighter in a singles match. */
	inline constexpr int32_t OpponentOf(int32_t Fighter) { return 1 - Fighter; }

	enum class EMatchPhase : uint8_t
	{
		NotStarted,
		Live,
		Finished,
	};

	enum class EFinish : uint8_t
	{
		None,
		Pinfall,
		Submission,
		RingOut,
		DoubleRingOut,
		TimeLimit,
	};

	enum class EPinBreak : uint8_t
	{
		None,
		KickOut,
		Released,
		LeftRing,
	};

	/** The referee's answer to a request. Anything but Accepted leaves the match unchanged. */
	enum class ERuling : uint8_t
	{
		Accepted,
		MatchNotLive,
		InvalidFighter,
		PinAlreadyActive,
		NoActivePin,
		OutsideRing,
	};

	enum class EMatchEvent : uint8_t
	{
		MatchStarted,
		PinStarted,
		PinCount,
		PinBroken,
		LeftRing,
		ReturnedToRing,
		RingOutCount,
		MatchEnded,
	};

	struct FMatchEvent
	{
		EMatchEvent Type = EMatchEvent::MatchStarted;
		int32_t Tick = 0;

		/** Pin events: the attacker. Ring events: whoever left or returned. MatchEnded: the winner. */
		int32_t Fighter = NoFighter;

		/** PinCount and RingOutCount only. */
		int32_t Count = 0;

		/** PinBroken only. */
		EPinBreak PinBreak = EPinBreak::None;

		bool operator==(const FMatchEvent&) const = default;
	};

	struct FMatchResult
	{
		EFinish Finish = EFinish::None;

		/** NoFighter for a draw. */
		int32_t Winner = NoFighter;
		int32_t DurationTicks = 0;
	};

	/**
	 * Decides counts and results. It knows nothing about actors, input, animation or AI.
	 *
	 * Each tick, submit the players' and AI's actions first, then call Step() once.
	 * A kick-out submitted on the tick of the final count therefore beats the count.
	 */
	class FMatchReferee
	{
	public:
		/** Starts a fresh match. Invalid rules are refused and leave the current match untouched. */
		[[nodiscard]] MATCHCORE_API ERulesError StartMatch(const FMatchRules& InRules);

		MATCHCORE_API ERuling BeginPin(int32_t Attacker);
		MATCHCORE_API ERuling KickOut();
		MATCHCORE_API ERuling ReleasePin();

		/** Safe to call every tick with the fighter's current location; repeats are ignored. */
		MATCHCORE_API ERuling SetOutside(int32_t Fighter, bool bOutside);

		/** Whether pins and submissions count at the fighters' current locations. */
		[[nodiscard]] MATCHCORE_API bool IsFallAllowed() const;

		/** The loser gives up in a submission hold. */
		MATCHCORE_API ERuling TapOut(int32_t Loser);

		/** Advances one tick. Does nothing unless the match is live. */
		MATCHCORE_API void Step();

		/** Returns events since the last call, oldest first, and clears them. */
		[[nodiscard]] MATCHCORE_API std::vector<FMatchEvent> TakeEvents();

		EMatchPhase GetPhase() const { return Phase; }
		const FMatchResult& GetResult() const { return Result; }
		int32_t GetElapsedTicks() const { return ElapsedTicks; }

		/** NoFighter when nobody is pinning. */
		int32_t GetPinAttacker() const { return PinAttacker; }

	private:
		static bool IsValidFighter(int32_t Fighter) { return Fighter >= 0 && Fighter < NumFighters; }

		ERuling BreakPin(EPinBreak Reason);
		void StepPin();
		void StepRingOut();
		void Finish(EFinish How, int32_t Winner);
		void Emit(EMatchEvent Type, int32_t Fighter, int32_t Count = 0, EPinBreak PinBreak = EPinBreak::None);

		FMatchRules Rules;
		EMatchPhase Phase = EMatchPhase::NotStarted;
		FMatchResult Result;
		int32_t ElapsedTicks = 0;

		int32_t PinAttacker = NoFighter;
		int32_t PinTicks = 0;

		std::array<bool, NumFighters> bIsOutside{};
		std::array<int32_t, NumFighters> OutsideTicks{};

		std::vector<FMatchEvent> Events;
	};
}
