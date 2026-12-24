#pragma once

#include "WrestlingMatch.h"

#include <cstdint>
#include <random>

namespace Ironrope
{
	/** How well the AI plays. It uses the same controls and rules as the player at every level. */
	struct FBrainTuning
	{
		/** Ticks between decisions. */
		int32_t ThinkTicks = 14;

		/** Average ticks between button presses while escaping a pin or hold. */
		int32_t MashTicks = 13;

		/** Chance to attempt a reversal when it sees an attack start. */
		float ReversalChance = 0.22f;
	};

	/** Decides one fighter's controls each tick, from what a player could also see. */
	class FOpponentBrain
	{
	public:
		MATCHCORE_API FOpponentBrain(int32_t InFighter, uint32_t Seed, const FBrainTuning& InTuning = {});

		[[nodiscard]] MATCHCORE_API FFighterInput Think(const FWrestlingMatch& Match);

	private:
		enum class EPlan : uint8_t
		{
			Approach,
			Strike,
			Grapple,
			Breathe,
			Taunt,
			Circle,
			Cover,
		};

		float Roll();
		EPlan ChoosePlan(const FWrestlingMatch& Match);
		void PressCoverButton(const FWrestlingMatch& Match, FFighterInput& Input);

		int32_t Fighter;
		FBrainTuning Tuning;
		std::mt19937 Random;
		EPlan Plan = EPlan::Approach;
		int32_t TicksUntilThink = 0;
		float CircleSide = 1.0f;
		bool bSawAttack = false;
	};
}
