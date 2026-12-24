#include "MatchReferee.h"

#include <utility>

namespace Ironrope
{
	ERulesError FMatchReferee::StartMatch(const FMatchRules& InRules)
	{
		const ERulesError Error = ValidateRules(InRules);
		if (Error != ERulesError::None)
		{
			return Error;
		}

		*this = FMatchReferee();
		Rules = InRules;
		Phase = EMatchPhase::Live;
		Emit(EMatchEvent::MatchStarted, NoFighter);
		return ERulesError::None;
	}

	ERuling FMatchReferee::BeginPin(int32_t Attacker)
	{
		if (Phase != EMatchPhase::Live)
		{
			return ERuling::MatchNotLive;
		}
		if (!IsValidFighter(Attacker))
		{
			return ERuling::InvalidFighter;
		}
		if (PinAttacker != NoFighter)
		{
			return ERuling::PinAlreadyActive;
		}
		if (!IsFallAllowed())
		{
			return ERuling::OutsideRing;
		}

		PinAttacker = Attacker;
		PinTicks = 0;
		Emit(EMatchEvent::PinStarted, Attacker);
		return ERuling::Accepted;
	}

	ERuling FMatchReferee::KickOut()
	{
		return BreakPin(EPinBreak::KickOut);
	}

	ERuling FMatchReferee::ReleasePin()
	{
		return BreakPin(EPinBreak::Released);
	}

	ERuling FMatchReferee::SetOutside(int32_t Fighter, bool bOutside)
	{
		if (Phase != EMatchPhase::Live)
		{
			return ERuling::MatchNotLive;
		}
		if (!IsValidFighter(Fighter))
		{
			return ERuling::InvalidFighter;
		}
		if (bIsOutside[Fighter] == bOutside)
		{
			return ERuling::Accepted;
		}

		bIsOutside[Fighter] = bOutside;
		OutsideTicks[Fighter] = 0;
		Emit(bOutside ? EMatchEvent::LeftRing : EMatchEvent::ReturnedToRing, Fighter);

		if (bOutside && PinAttacker != NoFighter && !Rules.bPinsAllowedOutside)
		{
			BreakPin(EPinBreak::LeftRing);
		}
		return ERuling::Accepted;
	}

	bool FMatchReferee::IsFallAllowed() const
	{
		return Rules.bPinsAllowedOutside || (!bIsOutside[0] && !bIsOutside[1]);
	}

	ERuling FMatchReferee::TapOut(int32_t Loser)
	{
		if (Phase != EMatchPhase::Live)
		{
			return ERuling::MatchNotLive;
		}
		if (!IsValidFighter(Loser))
		{
			return ERuling::InvalidFighter;
		}
		if (!IsFallAllowed())
		{
			return ERuling::OutsideRing;
		}

		Finish(EFinish::Submission, OpponentOf(Loser));
		return ERuling::Accepted;
	}

	void FMatchReferee::Step()
	{
		if (Phase != EMatchPhase::Live)
		{
			return;
		}

		++ElapsedTicks;

		// One referee, one job: a pin pauses the ring-out count, and time running out
		// waits for the pin to resolve, so a last-second pin can still win.
		if (PinAttacker != NoFighter)
		{
			StepPin();
			return;
		}

		if (Rules.bRingOutEnabled)
		{
			StepRingOut();
		}

		if (Phase == EMatchPhase::Live && Rules.TimeLimitTicks > 0 && ElapsedTicks >= Rules.TimeLimitTicks)
		{
			Finish(EFinish::TimeLimit, NoFighter);
		}
	}

	std::vector<FMatchEvent> FMatchReferee::TakeEvents()
	{
		return std::exchange(Events, {});
	}

	ERuling FMatchReferee::BreakPin(EPinBreak Reason)
	{
		if (Phase != EMatchPhase::Live)
		{
			return ERuling::MatchNotLive;
		}
		if (PinAttacker == NoFighter)
		{
			return ERuling::NoActivePin;
		}

		Emit(EMatchEvent::PinBroken, PinAttacker, 0, Reason);
		PinAttacker = NoFighter;
		PinTicks = 0;
		return ERuling::Accepted;
	}

	void FMatchReferee::StepPin()
	{
		++PinTicks;
		if (PinTicks % Rules.PinCountIntervalTicks != 0)
		{
			return;
		}

		const int32_t Count = PinTicks / Rules.PinCountIntervalTicks;
		Emit(EMatchEvent::PinCount, PinAttacker, Count);
		if (Count >= Rules.PinCountTarget)
		{
			Finish(EFinish::Pinfall, PinAttacker);
		}
	}

	void FMatchReferee::StepRingOut()
	{
		std::array<bool, NumFighters> bCountedOut{};
		for (int32_t Fighter = 0; Fighter < NumFighters; ++Fighter)
		{
			if (!bIsOutside[Fighter] || ++OutsideTicks[Fighter] % Rules.RingOutCountIntervalTicks != 0)
			{
				continue;
			}

			const int32_t Count = OutsideTicks[Fighter] / Rules.RingOutCountIntervalTicks;
			Emit(EMatchEvent::RingOutCount, Fighter, Count);
			bCountedOut[Fighter] = Count >= Rules.RingOutCountTarget;
		}

		// Check both before finishing, so fighter order never decides a tie.
		if (bCountedOut[0] && bCountedOut[1])
		{
			Finish(EFinish::DoubleRingOut, NoFighter);
		}
		else if (bCountedOut[0] || bCountedOut[1])
		{
			Finish(EFinish::RingOut, bCountedOut[0] ? 1 : 0);
		}
	}

	void FMatchReferee::Finish(EFinish How, int32_t Winner)
	{
		Phase = EMatchPhase::Finished;
		PinAttacker = NoFighter;
		Result = { How, Winner, ElapsedTicks };
		Emit(EMatchEvent::MatchEnded, Winner);
	}

	void FMatchReferee::Emit(EMatchEvent Type, int32_t Fighter, int32_t Count, EPinBreak PinBreak)
	{
		Events.push_back({ Type, ElapsedTicks, Fighter, Count, PinBreak });
	}
}
