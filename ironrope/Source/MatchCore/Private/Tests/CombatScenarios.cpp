#include "MatchScenarios.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "OpponentBrain.h"
#include "WrestlingMatch.h"

#include <algorithm>
#include <cmath>
#include <utility>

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

		constexpr FFighterInput Idle;
		constexpr FFighterInput Attack{ .bAttack = true };
		constexpr FFighterInput Grapple{ .bGrapple = true };
		constexpr FFighterInput Taunt{ .bTaunt = true };
		constexpr FFighterInput LegLockButton{ .bRunPressed = true };
		constexpr FFighterInput Pin{ .bPin = true };
		constexpr FFighterInput TapSpace{ .bBreathePressed = true };

		/** Plays a match with scripted input. Fighter 0 is the one under test unless a scenario says otherwise. */
		class FRing
		{
		public:
			explicit FRing(FFailures& OutFailures, const FMatchRules& Rules = {}, const std::array<FFighterStats, NumFighters>& Stats = {})
			{
				EXPECT_THAT(Match.Start(Rules, Stats) == ERulesError::None);
			}

			void Step(const FFighterInput& First = Idle, const FFighterInput& Second = Idle)
			{
				Match.Step({ First, Second });
				for (const FCombatEvent& Event : Match.TakeCombatEvents())
				{
					Events.push_back(Event);
				}
			}

			void Wait(int32_t Ticks)
			{
				for (int32_t Tick = 0; Tick < Ticks; ++Tick)
				{
					Step();
				}
			}

			/** Waits, with a limit so a broken rule fails the test instead of hanging it. */
			bool WaitFor(int32_t Fighter, EFighterState State, const FFighterInput& First = Idle, const FFighterInput& Second = Idle)
			{
				for (int32_t Tick = 0; Tick < 60 * TicksPerSecond; ++Tick)
				{
					if (Match.GetFighter(Fighter).State == State)
					{
						return true;
					}
					Step(First, Second);
				}
				return false;
			}

			/** Walks both fighters together until they touch, which every attack can reach. */
			void CloseIn()
			{
				for (int32_t Tick = 0; Tick < 2 * TicksPerSecond; ++Tick)
				{
					const FVec2 Gap = Match.GetFighter(1).Position - Match.GetFighter(0).Position;
					Step({ .Move = Gap.Normalized() }, { .Move = Gap.Normalized() * -1.0f });
				}
			}

			/** Knocks fighter 1 down with a throw and waits until fighter 0 can cover. */
			bool ThrowOpponent()
			{
				CloseIn();
				Step(Grapple);
				for (int32_t Tick = 0; Tick < 5 * TicksPerSecond; ++Tick)
				{
					if (Match.CanCoverOpponent(0))
					{
						return true;
					}
					const FVec2 Gap = Match.GetFighter(1).Position - Match.GetFighter(0).Position;
					Step({ .Move = Gap.Normalized() });
				}
				return false;
			}

			int64_t Count(ECombatEvent Type) const
			{
				return std::count_if(Events.begin(), Events.end(), [Type](const FCombatEvent& Event) { return Event.Type == Type; });
			}

			/** Whether the referee counts someone out during the next second and a bit. */
			bool CountsRingOut()
			{
				(void)Match.TakeMatchEvents();
				Wait(TicksPerSecond + 5);
				const std::vector<FMatchEvent> MatchEvents = Match.TakeMatchEvents();
				return std::any_of(MatchEvents.begin(), MatchEvents.end(), [](const FMatchEvent& Event) { return Event.Type == EMatchEvent::RingOutCount; });
			}

			const FFighter& operator[](int32_t Fighter) const { return Match.GetFighter(Fighter); }

			FWrestlingMatch Match;
			std::vector<FCombatEvent> Events;
		};

		void StrikeHitsOnceAndCostsStamina(FFailures& OutFailures)
		{
			FRing Ring(OutFailures);
			Ring.CloseIn();
			const float Stamina = Ring[0].Stamina;
			Ring.Step(Attack);
			EXPECT_THAT(Ring[0].Stamina < Stamina);
			Ring.Wait(40);
			EXPECT_THAT(Ring.Count(ECombatEvent::StrikeLanded) == 1);
			EXPECT_THAT(Ring[1].Health < MaxHealth);
			EXPECT_THAT(Ring[0].Health == MaxHealth);
		}

		void StrikeOutOfReachMisses(FFailures& OutFailures)
		{
			FRing Ring(OutFailures);
			Ring.Step(Attack);
			Ring.Wait(40);
			EXPECT_THAT(Ring.Count(ECombatEvent::StrikeLanded) == 0);
			EXPECT_THAT(Ring[1].Health == MaxHealth);
		}

		void ThirdStrikeKnocksDown(FFailures& OutFailures)
		{
			FRing Ring(OutFailures);
			Ring.CloseIn();
			for (int32_t Hit = 1; Hit <= 3; ++Hit)
			{
				EXPECT_THAT(Ring.Count(ECombatEvent::KnockedDown) == 0);
				Ring.Step(Attack);
				EXPECT_THAT(Ring.WaitFor(0, EFighterState::Free));
			}
			EXPECT_THAT(Ring.Count(ECombatEvent::StrikeLanded) == 3);
			EXPECT_THAT(Ring[1].State == EFighterState::Down);
		}

		void RunningStrikeKnocksDown(FFailures& OutFailures)
		{
			FRing Ring(OutFailures);
			while (Ring[1].Position.Y - Ring[0].Position.Y > 130.0f)
			{
				Ring.Step({ .Move = { 0.0f, 1.0f }, .bRun = true });
			}
			Ring.Step({ .Move = { 0.0f, 1.0f }, .bRun = true, .bAttack = true });
			Ring.Wait(20);
			EXPECT_THAT(Ring.Count(ECombatEvent::KnockedDown) == 1);
		}

		void EarlyPressIsBuffered(FFailures& OutFailures)
		{
			FRing Ring(OutFailures);
			Ring.CloseIn();
			Ring.Step(Attack);
			while (Ring[0].StateLength - Ring[0].StateTicks > 5)
			{
				Ring.Step();
			}
			EXPECT_THAT(Ring[0].State == EFighterState::Striking);
			Ring.Step(Attack);
			Ring.Wait(25);
			EXPECT_THAT(Ring.Count(ECombatEvent::StrikeLanded) == 2);
		}

		void OldPressIsForgotten(FFailures& OutFailures)
		{
			FRing Ring(OutFailures);
			Ring.Step(Attack);
			Ring.Step(Attack);
			EXPECT_THAT(Ring.WaitFor(0, EFighterState::Free));
			Ring.Step();
			EXPECT_THAT(Ring[0].State == EFighterState::Free);
		}

		void TimedGrappleReversesStrike(FFailures& OutFailures)
		{
			FRing Ring(OutFailures);
			Ring.CloseIn();
			Ring.Step(Attack);
			Ring.Wait(3);
			Ring.Step(Idle, Grapple);
			Ring.Wait(10);
			EXPECT_THAT(Ring.Count(ECombatEvent::Reversal) == 1);
			EXPECT_THAT(Ring.Count(ECombatEvent::StrikeLanded) == 0);
			EXPECT_THAT(Ring[1].Health == MaxHealth);
			EXPECT_THAT(Ring[0].State == EFighterState::Staggered);
		}

		void ThrowDamagesAndKnocksDown(FFailures& OutFailures)
		{
			FRing Ring(OutFailures);
			EXPECT_THAT(Ring.ThrowOpponent());
			EXPECT_THAT(Ring.Count(ECombatEvent::ThrowLanded) == 1);
			EXPECT_THAT(Ring[1].Health < MaxHealth);
			EXPECT_THAT(!Ring[1].bOutside);
		}

		void ThrowCanClearTheRopes(FFailures& OutFailures)
		{
			FRing Ring(OutFailures);
			// Fighter 0 follows the opponent to the ropes. The opponent stops short of climbing out.
			while (Ring[1].Position.Y < RingHalfSize - FighterRadius - 1.0f)
			{
				Ring.Step({ .Move = { 0.0f, 1.0f } }, { .Move = { 0.0f, 1.0f } });
			}
			while (Ring[1].Position.Y - Ring[0].Position.Y > 80.0f)
			{
				Ring.Step({ .Move = { 0.0f, 1.0f } });
			}
			Ring.Step(Grapple);
			EXPECT_THAT(Ring.WaitFor(1, EFighterState::Down));
			EXPECT_THAT(Ring[1].bOutside);
			EXPECT_THAT(Ring[1].Position.Y > RingHalfSize);
			EXPECT_THAT(Ring.CountsRingOut());
		}

		void EachButtonGivesItsOwnHold(FFailures& OutFailures)
		{
			const std::pair<FFighterInput, EHold> Buttons[] = {
				{ Grapple, EHold::RearChoke },
				{ Attack, EHold::ArmBar },
				{ LegLockButton, EHold::LegLock },
				{ Taunt, EHold::BackStretch },
			};
			for (const auto& [Button, Hold] : Buttons)
			{
				FRing Ring(OutFailures);
				EXPECT_THAT(Ring.ThrowOpponent());
				Ring.Step(Button);
				EXPECT_THAT(Ring[0].State == EFighterState::ApplyingHold);
				EXPECT_THAT(Ring[1].State == EFighterState::InHold);
				EXPECT_THAT(Ring.Match.GetActiveHold() == Hold);
			}
		}

		void MashingEscapesHold(FFailures& OutFailures)
		{
			FRing Ring(OutFailures);
			EXPECT_THAT(Ring.ThrowOpponent());
			Ring.Step(Attack);
			for (int32_t Tick = 0; Tick < 3 * TicksPerSecond && Ring[1].State == EFighterState::InHold; ++Tick)
			{
				Ring.Step(Idle, Tick % 8 == 0 ? TapSpace : Idle);
			}
			EXPECT_THAT(Ring.Count(ECombatEvent::HoldEscaped) == 1);
			EXPECT_THAT(Ring.Match.GetReferee().GetPhase() == EMatchPhase::Live);
			// Escaping gives the defender the first move.
			EXPECT_THAT(Ring[0].StateLength > Ring[1].StateLength);
		}

		void HurtFighterTapsOut(FFailures& OutFailures)
		{
			FRing Ring(OutFailures);
			// Strikes wear the opponent down without carrying them out of the ring, as repeated throws would.
			for (int32_t Combo = 0; Combo < 20 && Ring[1].Health > 25.0f; ++Combo)
			{
				Ring.CloseIn();
				for (int32_t Hit = 0; Hit < 3; ++Hit)
				{
					Ring.Step(Attack);
					EXPECT_THAT(Ring.WaitFor(0, EFighterState::Free));
				}
				EXPECT_THAT(Ring.WaitFor(1, EFighterState::Free, { .bBreathe = true }));
			}
			EXPECT_THAT(Ring[1].Health <= 25.0f);
			EXPECT_THAT(Ring.ThrowOpponent());
			Ring.Step(Taunt);
			Ring.Wait(8 * TicksPerSecond);
			EXPECT_THAT(Ring.Match.GetReferee().GetResult().Finish == EFinish::Submission);
			EXPECT_THAT(Ring.Match.GetReferee().GetResult().Winner == 0);
		}

		void PinWinsUnlessKickedOut(FFailures& OutFailures)
		{
			FRing Passive(OutFailures);
			EXPECT_THAT(Passive.ThrowOpponent());
			Passive.Step(Pin);
			EXPECT_THAT(Passive[1].State == EFighterState::Pinned);
			Passive.Wait(3 * TicksPerSecond);
			EXPECT_THAT(Passive.Match.GetReferee().GetResult().Finish == EFinish::Pinfall);
			EXPECT_THAT(Passive[0].State == EFighterState::Celebrating);

			FRing Fighting(OutFailures);
			EXPECT_THAT(Fighting.ThrowOpponent());
			Fighting.Step(Pin);
			for (int32_t Tick = 0; Tick < 3 * TicksPerSecond; ++Tick)
			{
				Fighting.Step(Idle, Tick % 8 == 0 ? TapSpace : Idle);
			}
			EXPECT_THAT(Fighting.Match.GetReferee().GetPhase() == EMatchPhase::Live);
		}

		void TauntPowersUpOneHit(FFailures& OutFailures)
		{
			const auto StrikeDamage = [&OutFailures](bool bTauntFirst)
			{
				FRing Ring(OutFailures);
				Ring.CloseIn();
				if (bTauntFirst)
				{
					Ring.Step(Taunt);
					EXPECT_THAT(Ring.WaitFor(0, EFighterState::Free));
					EXPECT_THAT(Ring[0].FiredUpTicksLeft > 0);
				}
				Ring.Step(Attack);
				Ring.Wait(15);
				EXPECT_THAT(Ring[0].FiredUpTicksLeft == 0);
				return MaxHealth - Ring[1].Health;
			};
			EXPECT_THAT(std::abs(StrikeDamage(true) - StrikeDamage(false) * 1.5f) < 0.001f);
		}

		void HoldingSpaceRefillsStamina(FFailures& OutFailures)
		{
			FRing Ring(OutFailures);
			for (int32_t Tick = 0; Tick < 30 * TicksPerSecond && Ring.Count(ECombatEvent::TooTired) == 0; ++Tick)
			{
				Ring.Step(Attack);
			}
			EXPECT_THAT(Ring.Count(ECombatEvent::TooTired) == 1);
			EXPECT_THAT(Ring.WaitFor(0, EFighterState::Breathing, { .bBreathe = true }));
			for (int32_t Tick = 0; Tick < 3 * TicksPerSecond; ++Tick)
			{
				Ring.Step({ .bBreathe = true });
			}
			EXPECT_THAT(Ring[0].Stamina == MaxStamina);
			Ring.Step();
			EXPECT_THAT(Ring[0].State == EFighterState::Free);
		}

		void PushingRopesClimbsOutAndBackIn(FFailures& OutFailures)
		{
			FRing Ring(OutFailures);
			EXPECT_THAT(Ring.WaitFor(0, EFighterState::Climbing, { .Move = { 0.0f, -1.0f } }));
			EXPECT_THAT(Ring.WaitFor(0, EFighterState::Free));
			EXPECT_THAT(Ring[0].bOutside);
			EXPECT_THAT(Ring.CountsRingOut());
			EXPECT_THAT(Ring.WaitFor(0, EFighterState::Climbing, { .Move = { 0.0f, 1.0f } }));
			EXPECT_THAT(Ring.WaitFor(0, EFighterState::Free));
			EXPECT_THAT(!Ring[0].bOutside);
			EXPECT_THAT(!Ring.CountsRingOut());
		}

		void StatsChangeSpeedPowerAndEndurance(FFailures& OutFailures)
		{
			// Fighter 0 has the higher stats. Both do the same things at the same time.
			FRing Ring(OutFailures, {}, { FFighterStats{ 1.2f, 1.2f, 1.2f }, FFighterStats{} });
			const FVec2 StartA = Ring[0].Position;
			const FVec2 StartB = Ring[1].Position;
			for (int32_t Tick = 0; Tick < 20; ++Tick)
			{
				Ring.Step({ .Move = { 1.0f, 0.0f }, .bRun = true }, { .Move = { 1.0f, 0.0f }, .bRun = true });
			}
			const float RatioMoved = (Ring[0].Position - StartA).Length() / (Ring[1].Position - StartB).Length();
			EXPECT_THAT(std::abs(RatioMoved - 1.2f) < 0.01f);

			// Standing still, then breathing, each recovers faster with more endurance.
			for (const FFighterInput& Recovery : { Idle, FFighterInput{ .bBreathe = true } })
			{
				const float LeadBefore = Ring[0].Stamina - Ring[1].Stamina;
				Ring.Step(Recovery, Recovery);
				Ring.Step(Recovery, Recovery);
				EXPECT_THAT(Ring[0].Stamina - Ring[1].Stamina > LeadBefore);
			}
			EXPECT_THAT(Ring[0].Stamina < MaxStamina);

			// Damage from one strike, one throw and half a second of an armlock.
			const auto DamageAtPower = [&OutFailures](float Power)
			{
				FRing Fight(OutFailures, {}, { FFighterStats{ 1.0f, Power, 1.0f }, FFighterStats{} });
				Fight.CloseIn();
				Fight.Step(Attack);
				Fight.Wait(TicksPerSecond);
				const float AfterStrike = Fight[1].Health;
				EXPECT_THAT(Fight.ThrowOpponent());
				const float AfterThrow = Fight[1].Health;
				Fight.Step(Attack);
				Fight.Wait(TicksPerSecond / 2);
				return std::array<float, 3>{ MaxHealth - AfterStrike, AfterStrike - AfterThrow, AfterThrow - Fight[1].Health };
			};
			const std::array<float, 3> Average = DamageAtPower(1.0f);
			const std::array<float, 3> Strong = DamageAtPower(1.2f);
			for (size_t Attempt = 0; Attempt < Average.size(); ++Attempt)
			{
				EXPECT_THAT(Average[Attempt] > 0.0f);
				EXPECT_THAT(std::abs(Strong[Attempt] - Average[Attempt] * 1.2f) < 0.001f);
			}
		}

		/** Plays the AI against itself, checking that nothing ever leaves its valid range. */
		void AiMatchesFinishFairlyAndReplay(FFailures& OutFailures)
		{
			const auto Play = [&OutFailures](uint32_t Seed)
			{
				FRing Ring(OutFailures);
				FOpponentBrain First(0, Seed * 2 + 1);
				FOpponentBrain Second(1, Seed * 2 + 2);
				while (Ring.Match.GetReferee().GetPhase() == EMatchPhase::Live)
				{
					Ring.Step(First.Think(Ring.Match), Second.Think(Ring.Match));
					for (int32_t Fighter = 0; Fighter < NumFighters; ++Fighter)
					{
						const FFighter& Self = Ring[Fighter];
						const bool bValid = Self.Health >= 0.0f && Self.Health <= MaxHealth
							&& Self.Stamina >= 0.0f && Self.Stamina <= MaxStamina
							&& std::abs(Self.Position.X) <= ArenaHalfSize && std::abs(Self.Position.Y) <= ArenaHalfSize;
						if (!bValid)
						{
							EXPECT_THAT(bValid);
							return Ring.Match.GetReferee().GetResult();
						}
					}
				}
				return Ring.Match.GetReferee().GetResult();
			};

			constexpr int32_t NumMatches = 200;
			int32_t FirstWins = 0;
			for (uint32_t Seed = 0; Seed < NumMatches; ++Seed)
			{
				const FMatchResult Result = Play(Seed);
				EXPECT_THAT(Result.Finish != EFinish::TimeLimit);
				FirstWins += Result.Winner == 0 ? 1 : 0;
			}
			EXPECT_THAT(FirstWins > NumMatches * 35 / 100 && FirstWins < NumMatches * 65 / 100);
			EXPECT_THAT(Play(3).DurationTicks == Play(3).DurationTicks);
		}
	}

	const std::vector<FScenario>& GetCombatScenarios()
	{
		static const std::vector<FScenario> Scenarios = {
			{ "StrikeHitsOnceAndCostsStamina", StrikeHitsOnceAndCostsStamina },
			{ "StrikeOutOfReachMisses", StrikeOutOfReachMisses },
			{ "ThirdStrikeKnocksDown", ThirdStrikeKnocksDown },
			{ "RunningStrikeKnocksDown", RunningStrikeKnocksDown },
			{ "EarlyPressIsBuffered", EarlyPressIsBuffered },
			{ "OldPressIsForgotten", OldPressIsForgotten },
			{ "TimedGrappleReversesStrike", TimedGrappleReversesStrike },
			{ "ThrowDamagesAndKnocksDown", ThrowDamagesAndKnocksDown },
			{ "ThrowCanClearTheRopes", ThrowCanClearTheRopes },
			{ "EachButtonGivesItsOwnHold", EachButtonGivesItsOwnHold },
			{ "MashingEscapesHold", MashingEscapesHold },
			{ "HurtFighterTapsOut", HurtFighterTapsOut },
			{ "PinWinsUnlessKickedOut", PinWinsUnlessKickedOut },
			{ "TauntPowersUpOneHit", TauntPowersUpOneHit },
			{ "HoldingSpaceRefillsStamina", HoldingSpaceRefillsStamina },
			{ "PushingRopesClimbsOutAndBackIn", PushingRopesClimbsOutAndBackIn },
			{ "StatsChangeSpeedPowerAndEndurance", StatsChangeSpeedPowerAndEndurance },
			{ "AiMatchesFinishFairlyAndReplay", AiMatchesFinishFairlyAndReplay },
		};
		return Scenarios;
	}
}

#undef EXPECT_THAT

#endif
