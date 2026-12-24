#include "OpponentBrain.h"

#include <cmath>

namespace Ironrope
{
	namespace
	{
		constexpr float AttackRange = 95.0f;
	}

	FOpponentBrain::FOpponentBrain(int32_t InFighter, uint32_t Seed, const FBrainTuning& InTuning)
		: Fighter(InFighter)
		, Tuning(InTuning)
		, Random(Seed)
	{
	}

	float FOpponentBrain::Roll()
	{
		// Standard distributions differ between compilers; this does not.
		return static_cast<float>(Random() % 10000u) / 10000.0f;
	}

	FFighterInput FOpponentBrain::Think(const FWrestlingMatch& Match)
	{
		const FFighter& Self = Match.GetFighter(Fighter);
		const FFighter& Other = Match.GetFighter(OpponentOf(Fighter));
		FFighterInput Input;

		switch (Self.State)
		{
		case EFighterState::Pinned:
		case EFighterState::InHold:
		case EFighterState::Down:
			Input.bBreathePressed = Roll() * static_cast<float>(Tuning.MashTicks) < 1.0f;
			return Input;

		case EFighterState::Free:
		case EFighterState::Breathing:
			break;

		default:
			TicksUntilThink = 0;
			return Input;
		}

		const bool bIncomingAttack = Other.State == EFighterState::Striking || Other.State == EFighterState::Grappling;
		const bool bNewAttack = bIncomingAttack && !bSawAttack;
		bSawAttack = bIncomingAttack;
		const FVec2 ToOther = Other.Position - Self.Position;
		if (bNewAttack && ToOther.Length() < 140.0f && Roll() < Tuning.ReversalChance)
		{
			Input.bGrapple = true;
			return Input;
		}

		// Getting back in the ring comes before everything else.
		if (Self.bOutside)
		{
			const bool bAlongX = std::abs(Self.Position.X) >= std::abs(Self.Position.Y);
			Input.Move = bAlongX ? FVec2{ -Self.Position.X, 0.0f } : FVec2{ 0.0f, -Self.Position.Y };
			return Input;
		}

		if (--TicksUntilThink <= 0)
		{
			TicksUntilThink = Tuning.ThinkTicks;
			Plan = ChoosePlan(Match);
			if (Plan == EPlan::Cover)
			{
				PressCoverButton(Match, Input);
				return Input;
			}
			Input.bAttack = Plan == EPlan::Strike;
			Input.bGrapple = Plan == EPlan::Grapple;
			Input.bTaunt = Plan == EPlan::Taunt;
		}

		switch (Plan)
		{
		case EPlan::Breathe:
			Input.bBreathe = true;
			break;
		case EPlan::Approach:
			Input.Move = ToOther;
			Input.bRun = ToOther.Length() > 260.0f && Self.Stamina > 50.0f;
			break;
		case EPlan::Circle:
			Input.Move = FVec2{ -ToOther.Y, ToOther.X } * CircleSide;
			break;
		default:
			break;
		}
		return Input;
	}

	FOpponentBrain::EPlan FOpponentBrain::ChoosePlan(const FWrestlingMatch& Match)
	{
		const FFighter& Self = Match.GetFighter(Fighter);
		const FFighter& Other = Match.GetFighter(OpponentOf(Fighter));
		const float Distance = (Other.Position - Self.Position).Length();
		const float Choice = Roll();

		if (Match.CanCoverOpponent(Fighter))
		{
			return EPlan::Cover;
		}
		if (Self.Stamina < 20.0f || (Self.Stamina < 55.0f && Distance > 200.0f))
		{
			return EPlan::Breathe;
		}

		// The opponent is outside: use the time to rest or play to the crowd.
		if (Other.bOutside)
		{
			return Self.Stamina < 80.0f ? EPlan::Breathe : EPlan::Taunt;
		}
		if (Other.State == EFighterState::Down)
		{
			return EPlan::Approach;
		}
		if (Distance > AttackRange)
		{
			CircleSide = Choice < 0.1f ? 1.0f : -1.0f;
			return Choice < 0.2f ? EPlan::Circle : EPlan::Approach;
		}
		if (Choice < 0.45f)
		{
			return EPlan::Strike;
		}
		return Choice < 0.75f ? EPlan::Grapple : EPlan::Circle;
	}

	void FOpponentBrain::PressCoverButton(const FWrestlingMatch& Match, FFighterInput& Input)
	{
		const FFighter& Other = Match.GetFighter(OpponentOf(Fighter));
		const float Choice = Roll();
		if (Choice < (Other.Health < 50.0f ? 0.6f : 0.25f))
		{
			Input.bPin = true;
		}
		else if (Choice < 0.7f)
		{
			Input.bGrapple = true;
		}
		else if (Choice < 0.8f)
		{
			Input.bAttack = true;
		}
		else if (Choice < 0.9f)
		{
			Input.bRunPressed = true;
		}
		else
		{
			Input.bTaunt = true;
		}
	}
}
