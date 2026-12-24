#include "MatchScenarios.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MatchReferee.h"

#include <algorithm>
#include <random>

#define EXPECT_THAT(Condition) \
	do \
	{ \
		if (!(Condition)) \
		{ \
			OutFailures.push_back("line " + std::to_string(__LINE__) + ": " #Condition); \
		} \
	} while (false)

namespace Ironrope::Tests
{
	namespace
	{
		using FFailures = std::vector<std::string>;

		FMatchReferee StartedMatch(FFailures& OutFailures, const FMatchRules& Rules = {})
		{
			FMatchReferee Referee;
			EXPECT_THAT(Referee.StartMatch(Rules) == ERulesError::None);
			return Referee;
		}

		void StepTicks(FMatchReferee& Referee, int32_t Ticks)
		{
			for (int32_t Tick = 0; Tick < Ticks; ++Tick)
			{
				Referee.Step();
			}
		}

		int64_t CountEvents(const std::vector<FMatchEvent>& Events, EMatchEvent Type)
		{
			return std::count_if(Events.begin(), Events.end(), [Type](const FMatchEvent& Event) { return Event.Type == Type; });
		}

		void PinfallOnThirdCount(FFailures& OutFailures)
		{
			FMatchReferee Referee = StartedMatch(OutFailures);
			EXPECT_THAT(Referee.BeginPin(1) == ERuling::Accepted);
			StepTicks(Referee, 179);
			EXPECT_THAT(Referee.GetPhase() == EMatchPhase::Live);
			Referee.Step();
			EXPECT_THAT(Referee.GetPhase() == EMatchPhase::Finished);
			EXPECT_THAT(Referee.GetResult().Finish == EFinish::Pinfall);
			EXPECT_THAT(Referee.GetResult().Winner == 1);
			EXPECT_THAT(Referee.GetResult().DurationTicks == 180);
			EXPECT_THAT(CountEvents(Referee.TakeEvents(), EMatchEvent::PinCount) == 3);
		}

		void KickOutBeatsFinalCount(FFailures& OutFailures)
		{
			FMatchReferee Referee = StartedMatch(OutFailures);
			Referee.BeginPin(0);
			StepTicks(Referee, 179);
			EXPECT_THAT(Referee.KickOut() == ERuling::Accepted);
			Referee.Step();
			EXPECT_THAT(Referee.GetPhase() == EMatchPhase::Live);
			EXPECT_THAT(Referee.GetPinAttacker() == NoFighter);
		}

		void NewPinRestartsCount(FFailures& OutFailures)
		{
			FMatchReferee Referee = StartedMatch(OutFailures);
			Referee.BeginPin(0);
			StepTicks(Referee, 150);
			EXPECT_THAT(Referee.ReleasePin() == ERuling::Accepted);
			Referee.BeginPin(0);
			StepTicks(Referee, 179);
			EXPECT_THAT(Referee.GetPhase() == EMatchPhase::Live);
			Referee.Step();
			EXPECT_THAT(Referee.GetResult().Finish == EFinish::Pinfall);
		}

		void LeavingRingBreaksPin(FFailures& OutFailures)
		{
			FMatchReferee Referee = StartedMatch(OutFailures);
			Referee.BeginPin(0);
			Referee.SetOutside(1, true);
			const std::vector<FMatchEvent> Events = Referee.TakeEvents();
			EXPECT_THAT(Events.back().Type == EMatchEvent::PinBroken);
			EXPECT_THAT(Events.back().PinBreak == EPinBreak::LeftRing);
			EXPECT_THAT(Referee.BeginPin(0) == ERuling::OutsideRing);
			Referee.SetOutside(1, false);
			EXPECT_THAT(Referee.BeginPin(0) == ERuling::Accepted);
		}

		void OutsidePinPausesRingOut(FFailures& OutFailures)
		{
			FMatchRules Rules;
			Rules.bPinsAllowedOutside = true;
			FMatchReferee Referee = StartedMatch(OutFailures, Rules);
			Referee.SetOutside(1, true);
			StepTicks(Referee, 599);
			EXPECT_THAT(Referee.BeginPin(0) == ERuling::Accepted);
			StepTicks(Referee, 120);
			EXPECT_THAT(Referee.GetPhase() == EMatchPhase::Live);
			Referee.KickOut();
			Referee.Step();
			EXPECT_THAT(Referee.GetResult().Finish == EFinish::RingOut);
			EXPECT_THAT(Referee.GetResult().Winner == 0);
		}

		void RingOutOnTenthCount(FFailures& OutFailures)
		{
			FMatchReferee Referee = StartedMatch(OutFailures);
			Referee.SetOutside(0, true);
			for (int32_t Tick = 0; Tick < 599; ++Tick)
			{
				// Repeating the same location must not restart the count.
				Referee.SetOutside(0, true);
				Referee.Step();
			}
			EXPECT_THAT(Referee.GetPhase() == EMatchPhase::Live);
			Referee.Step();
			EXPECT_THAT(Referee.GetResult().Finish == EFinish::RingOut);
			EXPECT_THAT(Referee.GetResult().Winner == 1);
		}

		void ReturningResetsRingOut(FFailures& OutFailures)
		{
			FMatchReferee Referee = StartedMatch(OutFailures);
			Referee.SetOutside(0, true);
			StepTicks(Referee, 599);
			Referee.SetOutside(0, false);
			Referee.SetOutside(0, true);
			StepTicks(Referee, 599);
			EXPECT_THAT(Referee.GetPhase() == EMatchPhase::Live);
		}

		void LateExitDoesNotForceDraw(FFailures& OutFailures)
		{
			FMatchReferee Referee = StartedMatch(OutFailures);
			Referee.SetOutside(0, true);
			StepTicks(Referee, 590);
			Referee.SetOutside(1, true);
			StepTicks(Referee, 10);
			EXPECT_THAT(Referee.GetResult().Finish == EFinish::RingOut);
			EXPECT_THAT(Referee.GetResult().Winner == 1);
		}

		void DoubleRingOutIsDraw(FFailures& OutFailures)
		{
			FMatchReferee Referee = StartedMatch(OutFailures);
			Referee.SetOutside(0, true);
			Referee.SetOutside(1, true);
			StepTicks(Referee, 600);
			EXPECT_THAT(Referee.GetResult().Finish == EFinish::DoubleRingOut);
			EXPECT_THAT(Referee.GetResult().Winner == NoFighter);
		}

		void RingOutCanBeDisabled(FFailures& OutFailures)
		{
			FMatchRules Rules;
			Rules.bRingOutEnabled = false;
			FMatchReferee Referee = StartedMatch(OutFailures, Rules);
			Referee.SetOutside(0, true);
			StepTicks(Referee, 1200);
			EXPECT_THAT(Referee.GetPhase() == EMatchPhase::Live);
		}

		void TimeLimitIsDraw(FFailures& OutFailures)
		{
			FMatchRules Rules;
			Rules.TimeLimitTicks = 100;
			FMatchReferee Referee = StartedMatch(OutFailures, Rules);
			StepTicks(Referee, 99);
			EXPECT_THAT(Referee.GetPhase() == EMatchPhase::Live);
			Referee.Step();
			EXPECT_THAT(Referee.GetResult().Finish == EFinish::TimeLimit);
			EXPECT_THAT(Referee.GetResult().Winner == NoFighter);
		}

		void TimeLimitWaitsForPin(FFailures& OutFailures)
		{
			FMatchRules Rules;
			Rules.TimeLimitTicks = 100;

			FMatchReferee Pinned = StartedMatch(OutFailures, Rules);
			StepTicks(Pinned, 99);
			Pinned.BeginPin(0);
			StepTicks(Pinned, 180);
			EXPECT_THAT(Pinned.GetResult().Finish == EFinish::Pinfall);

			FMatchReferee Escaped = StartedMatch(OutFailures, Rules);
			StepTicks(Escaped, 99);
			Escaped.BeginPin(0);
			StepTicks(Escaped, 60);
			Escaped.KickOut();
			Escaped.Step();
			EXPECT_THAT(Escaped.GetResult().Finish == EFinish::TimeLimit);
		}

		void ZeroTimeLimitMeansNoLimit(FFailures& OutFailures)
		{
			FMatchRules Rules;
			Rules.TimeLimitTicks = 0;
			FMatchReferee Referee = StartedMatch(OutFailures, Rules);
			StepTicks(Referee, 60 * 60 * TicksPerSecond);
			EXPECT_THAT(Referee.GetPhase() == EMatchPhase::Live);
		}

		void InvalidRequestsChangeNothing(FFailures& OutFailures)
		{
			FMatchReferee Referee;
			EXPECT_THAT(Referee.BeginPin(0) == ERuling::MatchNotLive);
			EXPECT_THAT(Referee.SetOutside(0, true) == ERuling::MatchNotLive);
			Referee.Step();
			EXPECT_THAT(Referee.GetElapsedTicks() == 0);

			EXPECT_THAT(Referee.StartMatch({}) == ERulesError::None);
			(void)Referee.TakeEvents();
			EXPECT_THAT(Referee.BeginPin(-1) == ERuling::InvalidFighter);
			EXPECT_THAT(Referee.BeginPin(NumFighters) == ERuling::InvalidFighter);
			EXPECT_THAT(Referee.SetOutside(NumFighters, true) == ERuling::InvalidFighter);
			EXPECT_THAT(Referee.KickOut() == ERuling::NoActivePin);
			EXPECT_THAT(Referee.TakeEvents().empty());

			Referee.BeginPin(0);
			EXPECT_THAT(Referee.BeginPin(1) == ERuling::PinAlreadyActive);
			EXPECT_THAT(Referee.GetPinAttacker() == 0);
		}

		void InvalidRulesAreRefused(FFailures& OutFailures)
		{
			FMatchReferee Referee = StartedMatch(OutFailures);
			StepTicks(Referee, 5);

			FMatchRules Rules;
			Rules.PinCountIntervalTicks = 0;
			EXPECT_THAT(Referee.StartMatch(Rules) == ERulesError::PinCountMustBePositive);
			Rules = {};
			Rules.RingOutCountTarget = 0;
			EXPECT_THAT(Referee.StartMatch(Rules) == ERulesError::RingOutCountMustBePositive);
			Rules.bRingOutEnabled = false;
			EXPECT_THAT(ValidateRules(Rules) == ERulesError::None);
			Rules.TimeLimitTicks = -1;
			EXPECT_THAT(Referee.StartMatch(Rules) == ERulesError::TimeLimitMustNotBeNegative);

			EXPECT_THAT(Referee.GetPhase() == EMatchPhase::Live);
			EXPECT_THAT(Referee.GetElapsedTicks() == 5);
		}

		void RematchStartsClean(FFailures& OutFailures)
		{
			FMatchReferee Referee = StartedMatch(OutFailures);
			Referee.SetOutside(0, true);
			StepTicks(Referee, 600);
			EXPECT_THAT(Referee.StartMatch({}) == ERulesError::None);
			EXPECT_THAT(Referee.GetElapsedTicks() == 0);
			EXPECT_THAT(Referee.GetResult().Finish == EFinish::None);
			EXPECT_THAT(Referee.TakeEvents().size() == 1);
			EXPECT_THAT(Referee.BeginPin(0) == ERuling::Accepted);
		}

		/** Plays a match with random but repeatable actions and returns its full event log. */
		std::vector<FMatchEvent> PlayRandomMatch(uint32_t Seed, FFailures& OutFailures)
		{
			std::mt19937 Random(Seed);
			FMatchRules Rules;
			Rules.TimeLimitTicks = 60 * TicksPerSecond;
			Rules.bPinsAllowedOutside = Random() % 2 == 0;
			FMatchReferee Referee = StartedMatch(OutFailures, Rules);

			// A pin can outlast the time limit, but only by its own full count.
			const int32_t LongestMatch = Rules.TimeLimitTicks + Rules.PinCountTarget * Rules.PinCountIntervalTicks;
			for (int32_t Tick = 0; Tick < LongestMatch; ++Tick)
			{
				const int32_t Fighter = static_cast<int32_t>(Random() % NumFighters);
				switch (Random() % 400)
				{
				case 0: case 1: Referee.BeginPin(Fighter); break;
				case 2: Referee.KickOut(); break;
				case 3: Referee.SetOutside(Fighter, true); break;
				case 4: Referee.SetOutside(Fighter, false); break;
				default: break;
				}
				Referee.Step();
			}
			EXPECT_THAT(Referee.GetPhase() == EMatchPhase::Finished);

			std::vector<FMatchEvent> Events = Referee.TakeEvents();
			EXPECT_THAT(CountEvents(Events, EMatchEvent::MatchEnded) == 1);
			EXPECT_THAT(Events.back().Type == EMatchEvent::MatchEnded);
			return Events;
		}

		void RandomMatchesEndOnceAndReplay(FFailures& OutFailures)
		{
			for (uint32_t Seed = 0; Seed < 200 && OutFailures.empty(); ++Seed)
			{
				const std::vector<FMatchEvent> First = PlayRandomMatch(Seed, OutFailures);
				EXPECT_THAT(First == PlayRandomMatch(Seed, OutFailures));
			}
		}
	}

	const std::vector<FScenario>& GetMatchScenarios()
	{
		static const std::vector<FScenario> Scenarios = {
			{ "PinfallOnThirdCount", PinfallOnThirdCount },
			{ "KickOutBeatsFinalCount", KickOutBeatsFinalCount },
			{ "NewPinRestartsCount", NewPinRestartsCount },
			{ "LeavingRingBreaksPin", LeavingRingBreaksPin },
			{ "OutsidePinPausesRingOut", OutsidePinPausesRingOut },
			{ "RingOutOnTenthCount", RingOutOnTenthCount },
			{ "ReturningResetsRingOut", ReturningResetsRingOut },
			{ "LateExitDoesNotForceDraw", LateExitDoesNotForceDraw },
			{ "DoubleRingOutIsDraw", DoubleRingOutIsDraw },
			{ "RingOutCanBeDisabled", RingOutCanBeDisabled },
			{ "TimeLimitIsDraw", TimeLimitIsDraw },
			{ "TimeLimitWaitsForPin", TimeLimitWaitsForPin },
			{ "ZeroTimeLimitMeansNoLimit", ZeroTimeLimitMeansNoLimit },
			{ "InvalidRequestsChangeNothing", InvalidRequestsChangeNothing },
			{ "InvalidRulesAreRefused", InvalidRulesAreRefused },
			{ "RematchStartsClean", RematchStartsClean },
			{ "RandomMatchesEndOnceAndReplay", RandomMatchesEndOnceAndReplay },
		};
		return Scenarios;
	}
}

#undef EXPECT_THAT

#endif
