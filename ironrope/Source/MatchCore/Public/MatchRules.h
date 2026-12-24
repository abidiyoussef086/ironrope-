#pragma once

#include <cstdint>

namespace Ironrope
{
	/** The match simulation always advances in fixed ticks, whatever the render rate. */
	inline constexpr int32_t TicksPerSecond = 60;

	/** Singles matches only for now. Tag and multi-person rules need their own design. */
	inline constexpr int32_t NumFighters = 2;

	/** Rules for one match. Plain data, so data assets and title matches can fill it in later. */
	struct FMatchRules
	{
		int32_t PinCountTarget = 3;
		int32_t PinCountIntervalTicks = TicksPerSecond;

		/** When true, pins and submissions count anywhere and leaving the ring does not break one. */
		bool bPinsAllowedOutside = false;

		bool bRingOutEnabled = true;
		int32_t RingOutCountTarget = 10;
		int32_t RingOutCountIntervalTicks = TicksPerSecond;

		/** 0 means no time limit. */
		int32_t TimeLimitTicks = 10 * 60 * TicksPerSecond;
	};

	enum class ERulesError : uint8_t
	{
		None,
		PinCountMustBePositive,
		RingOutCountMustBePositive,
		TimeLimitMustNotBeNegative,
	};

	/** Reports the first problem that would make the match impossible to run. */
	[[nodiscard]] MATCHCORE_API ERulesError ValidateRules(const FMatchRules& Rules);
}
