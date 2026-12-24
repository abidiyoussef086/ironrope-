#include "WrestlingMatch.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Ironrope
{
	namespace
	{
		// Tuning. Times are ticks (60 per second), distances centimeters.
		constexpr float WalkSpeed = 230.0f / TicksPerSecond;
		constexpr float RunSpeed = 430.0f / TicksPerSecond;
		constexpr float RunStaminaPerTick = 0.15f;
		constexpr float RestStaminaPerTick = 0.04f;
		constexpr float BreatheStaminaPerTick = 0.6f;
		constexpr float BreathingDamageScale = 1.5f;

		struct FAttackTuning
		{
			int32_t Startup;
			int32_t Active;
			int32_t Recovery;
			float Reach;
			float Damage;
			float StaminaCost;

			constexpr int32_t Length() const { return Startup + Active + Recovery; }
		};

		constexpr FAttackTuning Strike{ 8, 3, 14, 115.0f, 2.5f, 4.0f };
		constexpr FAttackTuning RunningStrike{ 10, 6, 28, 135.0f, 5.0f, 9.0f };
		constexpr FAttackTuning Grapple{ 12, 4, 24, 105.0f, 6.0f, 7.0f };

		// Pressing grapple this soon before being hit reverses the attack.
		constexpr int32_t ReversalWindow = 10;
		constexpr float MinFacingDot = 0.5f;

		constexpr int32_t ComboLength = 3;
		constexpr int32_t ComboWindow = 45;
		constexpr int32_t StaggerTicks = 18;
		constexpr int32_t ReversedTicks = 50;
		constexpr int32_t ThrowTicks = 42;
		constexpr float ThrowDistance = 150.0f;
		constexpr int32_t GetUpTicks = 28;
		constexpr int32_t DownTicksFresh = 80;
		constexpr float DownTicksPerLostHealth = 1.2f;
		constexpr int32_t DownTicksPerPress = 5;

		constexpr int32_t TauntTicks = 70;
		constexpr int32_t FiredUpTicks = 10 * TicksPerSecond;
		constexpr float FiredUpDamageScale = 1.5f;

		// Long enough to forgive an early press, short enough that nothing fires unexpectedly.
		constexpr int32_t BufferTicks = 8;

		constexpr int32_t EdgePushNeeded = 18;
		constexpr int32_t ClimbTicks = 40;
		constexpr float ApronGap = FighterRadius + 15.0f;

		constexpr float CoverReach = 140.0f;
		constexpr float HoldStart = 0.5f;
		constexpr float HoldEscapePerPress = 0.05f;
		constexpr int32_t MaxHoldTicks = 8 * TicksPerSecond;

		constexpr std::array<FHoldTuning, static_cast<size_t>(EHold::Count)> Holds = { {
			{ 0.0032f, 0.010f, 0.12f, 6.0f },  // RearChoke: wears down stamina
			{ 0.0034f, 0.030f, 0.02f, 8.0f },  // ArmBar: most damage
			{ 0.0030f, 0.018f, 0.06f, 5.0f },  // LegLock: cheap all-rounder
			{ 0.0042f, 0.012f, 0.04f, 14.0f }, // BackStretch: tightest, but costly
		} };

		const FAttackTuning& GetAttack(const FFighter& Fighter)
		{
			if (Fighter.State == EFighterState::Grappling)
			{
				return Grapple;
			}
			return Fighter.bRunningStrike ? RunningStrike : Strike;
		}

		float Dot(FVec2 A, FVec2 B)
		{
			return A.X * B.X + A.Y * B.Y;
		}

		bool HasMoveButton(const FFighterInput& Input)
		{
			return Input.bAttack || Input.bGrapple || Input.bTaunt || Input.bRunPressed || Input.bPin;
		}

		/** This tick's input, with a recent buffered press added if no newer button replaces it. */
		FFighterInput WithBufferedButtons(FFighter& Fighter, const FFighterInput& Input)
		{
			FFighterInput Result = Input;
			if (std::exchange(Fighter.BufferTicksLeft, 0) > 0 && !HasMoveButton(Input))
			{
				Result.bAttack = Fighter.Buffered.bAttack;
				Result.bGrapple = Fighter.Buffered.bGrapple;
				Result.bTaunt = Fighter.Buffered.bTaunt;
				Result.bRunPressed = Fighter.Buffered.bRunPressed;
				Result.bPin = Fighter.Buffered.bPin;
			}
			return Result;
		}

		bool CanTurn(EFighterState State)
		{
			return State == EFighterState::Free || State == EFighterState::Taunting || State == EFighterState::Breathing;
		}

		/** States that a strike or throw can hit. Fighters on the mat are covered, not struck. */
		bool CanBeHit(EFighterState State)
		{
			switch (State)
			{
			case EFighterState::Free:
			case EFighterState::Striking:
			case EFighterState::Grappling:
			case EFighterState::Staggered:
			case EFighterState::Taunting:
			case EFighterState::Breathing:
				return true;
			default:
				return false;
			}
		}
	}

	float FVec2::Length() const
	{
		return std::sqrt(X * X + Y * Y);
	}

	FVec2 FVec2::Normalized() const
	{
		const float Size = Length();
		return Size > 0.0001f ? *this * (1.0f / Size) : FVec2{};
	}

	const FHoldTuning& GetHoldTuning(EHold Hold)
	{
		return Holds[static_cast<size_t>(Hold)];
	}

	ERulesError FWrestlingMatch::Start(const FMatchRules& Rules, const std::array<FFighterStats, NumFighters>& Stats)
	{
		const ERulesError Error = ValidateRules(Rules);
		if (Error != ERulesError::None)
		{
			return Error;
		}

		*this = FWrestlingMatch();
		for (int32_t Fighter = 0; Fighter < NumFighters; ++Fighter)
		{
			Fighters[Fighter].Stats = Stats[Fighter];
		}
		Fighters[0].Position = { 0.0f, -150.0f };
		Fighters[0].Facing = { 0.0f, 1.0f };
		Fighters[1].Position = { 0.0f, 150.0f };
		Fighters[1].Facing = { 0.0f, -1.0f };
		return Referee.StartMatch(Rules);
	}

	void FWrestlingMatch::Step(const std::array<FFighterInput, NumFighters>& Inputs)
	{
		if (Referee.GetPhase() != EMatchPhase::Live)
		{
			return;
		}

		for (int32_t Fighter = 0; Fighter < NumFighters; ++Fighter)
		{
			AdvanceState(Fighter, Inputs[Fighter]);
		}
		SeparateFighters();
		ResolveHits();

		for (int32_t Fighter = 0; Fighter < NumFighters; ++Fighter)
		{
			if (Fighters[Fighter].State == EFighterState::Pinned)
			{
				StepPin(Inputs[Fighter]);
			}
			else if (Fighters[Fighter].State == EFighterState::InHold)
			{
				StepHold(Inputs[Fighter]);
			}
		}

		Referee.Step();

		if (Referee.GetPhase() == EMatchPhase::Finished && Referee.GetResult().Winner != NoFighter)
		{
			const int32_t Winner = Referee.GetResult().Winner;
			SetState(Winner, EFighterState::Celebrating);
			if (Fighters[OpponentOf(Winner)].State != EFighterState::Free)
			{
				SetState(OpponentOf(Winner), EFighterState::Down);
			}
		}
	}

	float FWrestlingMatch::GetKickOutProgress() const
	{
		const int32_t Attacker = Referee.GetPinAttacker();
		if (Attacker == NoFighter)
		{
			return 0.0f;
		}
		return static_cast<float>(KickOutPresses) / static_cast<float>(PressesToKickOut(OpponentOf(Attacker)));
	}

	bool FWrestlingMatch::CanCoverOpponent(int32_t Fighter) const
	{
		const FFighter& Self = Fighters[Fighter];
		const FFighter& Other = Fighters[OpponentOf(Fighter)];
		return Self.State == EFighterState::Free
			&& Other.State == EFighterState::Down
			&& Self.bOutside == Other.bOutside
			&& (Other.Position - Self.Position).Length() <= CoverReach
			&& Referee.IsFallAllowed();
	}

	std::vector<FCombatEvent> FWrestlingMatch::TakeCombatEvents()
	{
		return std::exchange(CombatEvents, {});
	}

	std::vector<FMatchEvent> FWrestlingMatch::TakeMatchEvents()
	{
		return Referee.TakeEvents();
	}

	void FWrestlingMatch::SetState(int32_t Fighter, EFighterState State, int32_t Length)
	{
		FFighter& Self = Fighters[Fighter];
		Self.State = State;
		Self.StateTicks = 0;
		Self.StateLength = Length;
		Self.EdgePushTicks = 0;
		Self.bRunning = false;
	}

	bool FWrestlingMatch::SpendStamina(int32_t Fighter, float Cost)
	{
		if (Fighters[Fighter].Stamina < Cost)
		{
			CombatEvents.push_back({ ECombatEvent::TooTired, Fighter });
			return false;
		}
		Fighters[Fighter].Stamina -= Cost;
		return true;
	}

	float FWrestlingMatch::ConsumeDamageBonus(int32_t Fighter)
	{
		return std::exchange(Fighters[Fighter].FiredUpTicksLeft, 0) > 0 ? FiredUpDamageScale : 1.0f;
	}

	void FWrestlingMatch::AdvanceState(int32_t Fighter, const FFighterInput& Input)
	{
		FFighter& Self = Fighters[Fighter];
		++Self.StateTicks;
		BufferButtons(Fighter, Input);
		Self.FiredUpTicksLeft = std::max(0, Self.FiredUpTicksLeft - 1);
		if (Self.ComboTicksLeft > 0 && --Self.ComboTicksLeft == 0)
		{
			Self.ComboHits = 0;
		}

		if (Self.State == EFighterState::Breathing && !Input.bBreathe)
		{
			SetState(Fighter, EFighterState::Free);
		}
		if (Self.State == EFighterState::Down && Input.bBreathePressed)
		{
			Self.StateTicks += DownTicksPerPress;
		}

		const bool bElapsed = Self.StateLength > 0 && Self.StateTicks >= Self.StateLength;
		switch (Self.State)
		{
		case EFighterState::Free:
			StepFree(Fighter, WithBufferedButtons(Self, Input));
			break;

		case EFighterState::Breathing:
			Self.Stamina = std::min(MaxStamina, Self.Stamina + BreatheStaminaPerTick * Self.Stats.Endurance);
			break;

		case EFighterState::Taunting:
			if (bElapsed)
			{
				Self.FiredUpTicksLeft = FiredUpTicks;
				SetState(Fighter, EFighterState::Free);
			}
			break;

		case EFighterState::Climbing:
		case EFighterState::BeingThrown:
		{
			const float Progress = std::min(1.0f, static_cast<float>(Self.StateTicks) / static_cast<float>(Self.StateLength));
			Self.Position = Self.MoveFrom + (Self.MoveTo - Self.MoveFrom) * Progress;
			if (bElapsed && Self.State == EFighterState::BeingThrown)
			{
				LandThrow(OpponentOf(Fighter));
			}
			else if (bElapsed)
			{
				Self.bOutside = !Self.bOutside;
				Referee.SetOutside(Fighter, Self.bOutside);
				SetState(Fighter, EFighterState::Free);
			}
			break;
		}

		case EFighterState::Down:
			if (bElapsed)
			{
				SetState(Fighter, EFighterState::GettingUp, GetUpTicks);
			}
			break;

		case EFighterState::Striking:
		case EFighterState::Grappling:
		case EFighterState::Throwing:
		case EFighterState::Staggered:
		case EFighterState::GettingUp:
			if (bElapsed)
			{
				SetState(Fighter, EFighterState::Free);
			}
			break;

		default:
			break;
		}
	}

	void FWrestlingMatch::BufferButtons(int32_t Fighter, const FFighterInput& Input)
	{
		FFighter& Self = Fighters[Fighter];
		if (Self.State != EFighterState::Free && HasMoveButton(Input))
		{
			Self.Buffered = Input;
			Self.BufferTicksLeft = BufferTicks;
		}
		else if (Self.BufferTicksLeft > 0)
		{
			--Self.BufferTicksLeft;
		}
	}

	void FWrestlingMatch::StepFree(int32_t Fighter, const FFighterInput& Input)
	{
		FFighter& Self = Fighters[Fighter];
		if (TryGroundAction(Fighter, Input))
		{
			return;
		}

		if (Input.bAttack)
		{
			const bool bWasRunning = Self.bRunning;
			const FAttackTuning& Attack = bWasRunning ? RunningStrike : Strike;
			if (SpendStamina(Fighter, Attack.StaminaCost))
			{
				SetState(Fighter, EFighterState::Striking, Attack.Length());
				Self.bRunningStrike = bWasRunning;
				return;
			}
		}
		else if (Input.bGrapple)
		{
			if (SpendStamina(Fighter, Grapple.StaminaCost))
			{
				SetState(Fighter, EFighterState::Grappling, Grapple.Length());
				return;
			}
		}
		else if (Input.bTaunt)
		{
			SetState(Fighter, EFighterState::Taunting, TauntTicks);
			CombatEvents.push_back({ ECombatEvent::Taunt, Fighter });
			return;
		}
		else if (Input.bBreathe)
		{
			SetState(Fighter, EFighterState::Breathing);
			return;
		}

		MoveFighter(Fighter, Input);
	}

	bool FWrestlingMatch::TryGroundAction(int32_t Fighter, const FFighterInput& Input)
	{
		if (!CanCoverOpponent(Fighter))
		{
			return false;
		}

		const int32_t Opponent = OpponentOf(Fighter);
		if (Input.bPin)
		{
			if (Referee.BeginPin(Fighter) == ERuling::Accepted)
			{
				KickOutPresses = 0;
				SetState(Fighter, EFighterState::Pinning);
				SetState(Opponent, EFighterState::Pinned);
				return true;
			}
			return false;
		}

		EHold Hold = EHold::Count;
		if (Input.bGrapple) { Hold = EHold::RearChoke; }
		else if (Input.bAttack) { Hold = EHold::ArmBar; }
		else if (Input.bRunPressed) { Hold = EHold::LegLock; }
		else if (Input.bTaunt) { Hold = EHold::BackStretch; }

		if (Hold == EHold::Count || !SpendStamina(Fighter, GetHoldTuning(Hold).StaminaCost))
		{
			return false;
		}

		ActiveHold = Hold;
		HoldTension = HoldStart;
		SetState(Fighter, EFighterState::ApplyingHold);
		SetState(Opponent, EFighterState::InHold);
		CombatEvents.push_back({ ECombatEvent::HoldStarted, Fighter });
		return true;
	}

	void FWrestlingMatch::MoveFighter(int32_t Fighter, const FFighterInput& Input)
	{
		FFighter& Self = Fighters[Fighter];
		const FFighter& Other = Fighters[OpponentOf(Fighter)];

		const FVec2 Direction = Input.Move.Normalized();
		const float Amount = std::min(1.0f, Input.Move.Length());
		const bool bMoving = Amount > 0.1f;

		Self.bRunning = bMoving && Input.bRun && Self.Stamina > RunStaminaPerTick;
		Self.Stamina = Self.bRunning
			? Self.Stamina - RunStaminaPerTick
			: std::min(MaxStamina, Self.Stamina + RestStaminaPerTick * Self.Stats.Endurance);

		if (bMoving)
		{
			Self.Position = Self.Position + Direction * (Amount * (Self.bRunning ? RunSpeed : WalkSpeed) * Self.Stats.Speed);
			Self.Facing = Direction;
		}

		// Square up to a nearby opponent so attacks go where the player expects.
		const FVec2 ToOther = Other.Position - Self.Position;
		if (!Self.bRunning && CanTurn(Self.State) && Self.bOutside == Other.bOutside && ToOther.Length() < 260.0f && ToOther.Length() > 1.0f)
		{
			Self.Facing = ToOther.Normalized();
		}

		StepEdge(Fighter, bMoving ? Direction : FVec2{});
		if (Self.State == EFighterState::Free)
		{
			ConstrainToZone(Fighter);
		}
	}

	void FWrestlingMatch::StepEdge(int32_t Fighter, FVec2 Direction)
	{
		FFighter& Self = Fighters[Fighter];
		const bool bAlongX = std::abs(Self.Position.X) >= std::abs(Self.Position.Y);
		const float Along = bAlongX ? Self.Position.X : Self.Position.Y;
		const float Side = Along < 0.0f ? -1.0f : 1.0f;
		const float Push = (bAlongX ? Direction.X : Direction.Y) * Side;

		const float Edge = RingHalfSize + (Self.bOutside ? FighterRadius : -FighterRadius);
		const bool bPushing = Self.bOutside
			? Push < -0.7f && std::abs(Along) <= Edge + 1.0f
			: Push > 0.7f && std::abs(Along) >= Edge - 1.0f;

		Self.EdgePushTicks = bPushing ? Self.EdgePushTicks + 1 : 0;
		if (Self.EdgePushTicks < EdgePushNeeded)
		{
			return;
		}

		const float Target = Side * (RingHalfSize + (Self.bOutside ? -ApronGap : ApronGap));
		SetState(Fighter, EFighterState::Climbing, ClimbTicks);
		Self.MoveFrom = Self.Position;
		Self.MoveTo = bAlongX ? FVec2{ Target, Self.Position.Y } : FVec2{ Self.Position.X, Target };
	}

	void FWrestlingMatch::ConstrainToZone(int32_t Fighter)
	{
		FFighter& Self = Fighters[Fighter];
		if (!Self.bOutside)
		{
			const float Limit = RingHalfSize - FighterRadius;
			Self.Position = { std::clamp(Self.Position.X, -Limit, Limit), std::clamp(Self.Position.Y, -Limit, Limit) };
			return;
		}

		const float Limit = ArenaHalfSize - FighterRadius;
		Self.Position = { std::clamp(Self.Position.X, -Limit, Limit), std::clamp(Self.Position.Y, -Limit, Limit) };

		const float Edge = RingHalfSize + FighterRadius;
		const FVec2 Depth{ Edge - std::abs(Self.Position.X), Edge - std::abs(Self.Position.Y) };
		if (Depth.X > 0.0f && Depth.Y > 0.0f)
		{
			float& Axis = Depth.X < Depth.Y ? Self.Position.X : Self.Position.Y;
			Axis = std::copysign(Edge, Axis);
		}
	}

	void FWrestlingMatch::SeparateFighters()
	{
		FFighter& A = Fighters[0];
		FFighter& B = Fighters[1];
		const bool bBothStanding = CanBeHit(A.State) && CanBeHit(B.State);
		if (!bBothStanding || A.bOutside != B.bOutside)
		{
			return;
		}

		const FVec2 Offset = B.Position - A.Position;
		const float Distance = Offset.Length();
		const float Overlap = 2.0f * FighterRadius - Distance;
		if (Overlap <= 0.0f)
		{
			return;
		}

		const FVec2 Direction = Distance > 0.01f ? Offset * (1.0f / Distance) : FVec2{ 1.0f, 0.0f };
		A.Position = A.Position - Direction * (Overlap * 0.5f);
		B.Position = B.Position + Direction * (Overlap * 0.5f);
		ConstrainToZone(0);
		ConstrainToZone(1);
	}

	bool FWrestlingMatch::IsHitLanding(int32_t Fighter) const
	{
		const FFighter& Self = Fighters[Fighter];
		const FFighter& Other = Fighters[OpponentOf(Fighter)];
		if (Self.State != EFighterState::Striking && Self.State != EFighterState::Grappling)
		{
			return false;
		}

		const FAttackTuning& Attack = GetAttack(Self);
		const FVec2 ToOther = Other.Position - Self.Position;
		return Self.StateTicks >= Attack.Startup
			&& Self.StateTicks < Attack.Startup + Attack.Active
			&& CanBeHit(Other.State)
			&& Self.bOutside == Other.bOutside
			&& ToOther.Length() <= Attack.Reach
			&& Dot(Self.Facing, ToOther.Normalized()) >= MinFacingDot;
	}

	bool FWrestlingMatch::IsTimedReversal(int32_t Defender) const
	{
		const FFighter& Self = Fighters[Defender];
		return Self.State == EFighterState::Grappling && Self.StateTicks <= ReversalWindow;
	}

	void FWrestlingMatch::ResolveHits()
	{
		const std::array<bool, NumFighters> bLands = { IsHitLanding(0), IsHitLanding(1) };
		if (bLands[0] && bLands[1])
		{
			// A strike beats a grapple. Two of the same kind cancel out.
			const EFighterState A = Fighters[0].State;
			const EFighterState B = Fighters[1].State;
			if (A == B)
			{
				SetState(0, EFighterState::Staggered, StaggerTicks);
				SetState(1, EFighterState::Staggered, StaggerTicks);
				return;
			}
			ApplyHit(A == EFighterState::Striking ? 0 : 1);
			return;
		}
		if (bLands[0])
		{
			ApplyHit(0);
		}
		else if (bLands[1])
		{
			ApplyHit(1);
		}
	}

	void FWrestlingMatch::ApplyHit(int32_t Attacker)
	{
		const int32_t Defender = OpponentOf(Attacker);
		FFighter& Self = Fighters[Attacker];
		FFighter& Other = Fighters[Defender];

		if (IsTimedReversal(Defender))
		{
			SetState(Defender, EFighterState::Free);
			SetState(Attacker, EFighterState::Staggered, ReversedTicks);
			Self.ComboHits = 0;
			CombatEvents.push_back({ ECombatEvent::Reversal, Defender });
			return;
		}

		if (Self.State == EFighterState::Grappling)
		{
			// Thrown the way the attacker faces, which can carry the opponent over the ropes.
			Other.MoveFrom = Other.Position;
			Other.MoveTo = Other.Position + Self.Facing * ThrowDistance;
			Other.Facing = Self.Facing * -1.0f;
			SetState(Attacker, EFighterState::Throwing, ThrowTicks);
			SetState(Defender, EFighterState::BeingThrown, ThrowTicks);
			return;
		}

		const bool bRunningStrike = Self.bRunningStrike;
		const float Exposed = Other.State == EFighterState::Breathing ? BreathingDamageScale : 1.0f;
		const float Damage = (bRunningStrike ? RunningStrike : Strike).Damage * Self.Stats.Power * Exposed * ConsumeDamageBonus(Attacker);
		Other.Health = std::max(0.0f, Other.Health - Damage);
		Other.ComboHits = 0;
		CombatEvents.push_back({ ECombatEvent::StrikeLanded, Attacker });

		// End the swing's active frames, so one strike cannot land twice.
		Self.StateTicks = GetAttack(Self).Startup + GetAttack(Self).Active;
		++Self.ComboHits;
		Self.ComboTicksLeft = ComboWindow;

		if (bRunningStrike || Self.ComboHits >= ComboLength)
		{
			Self.ComboHits = 0;
			KnockDown(Defender);
		}
		else
		{
			SetState(Defender, EFighterState::Staggered, StaggerTicks);
		}
	}

	void FWrestlingMatch::KnockDown(int32_t Fighter)
	{
		const float LostHealth = MaxHealth - Fighters[Fighter].Health;
		SetState(Fighter, EFighterState::Down, DownTicksFresh + static_cast<int32_t>(LostHealth * DownTicksPerLostHealth));
		CombatEvents.push_back({ ECombatEvent::KnockedDown, Fighter });
	}

	void FWrestlingMatch::LandThrow(int32_t Attacker)
	{
		const int32_t Defender = OpponentOf(Attacker);
		FFighter& Other = Fighters[Defender];
		Other.Health = std::max(0.0f, Other.Health - Grapple.Damage * Fighters[Attacker].Stats.Power * ConsumeDamageBonus(Attacker));

		const bool bPastRopes = std::abs(Other.Position.X) > RingHalfSize || std::abs(Other.Position.Y) > RingHalfSize;
		if (!Other.bOutside && bPastRopes)
		{
			Other.bOutside = true;
			Referee.SetOutside(Defender, true);
		}
		ConstrainToZone(Defender);
		CombatEvents.push_back({ ECombatEvent::ThrowLanded, Attacker });
		KnockDown(Defender);
	}

	int32_t FWrestlingMatch::PressesToKickOut(int32_t Defender) const
	{
		const FFighter& Self = Fighters[Defender];
		return 4 + static_cast<int32_t>((MaxHealth - Self.Health) * 0.12f + (MaxStamina - Self.Stamina) * 0.04f);
	}

	void FWrestlingMatch::StepPin(const FFighterInput& DefenderInput)
	{
		const int32_t Attacker = Referee.GetPinAttacker();
		KickOutPresses += DefenderInput.bBreathePressed ? 1 : 0;
		if (KickOutPresses >= PressesToKickOut(OpponentOf(Attacker)) && Referee.KickOut() == ERuling::Accepted)
		{
			ReleaseGroundwork(Attacker);
		}
	}

	void FWrestlingMatch::StepHold(const FFighterInput& DefenderInput)
	{
		const int32_t Defender = Fighters[0].State == EFighterState::InHold ? 0 : 1;
		const int32_t Attacker = OpponentOf(Defender);
		FFighter& Other = Fighters[Defender];
		const FHoldTuning& Hold = GetHoldTuning(ActiveHold);

		Other.Health = std::max(0.0f, Other.Health - Hold.DamagePerTick * Fighters[Attacker].Stats.Power);
		Other.Stamina = std::max(0.0f, Other.Stamina - Hold.StaminaDrainPerTick);

		const float Weakness = 0.4f + (MaxHealth - Other.Health) / MaxHealth;
		HoldTension += Hold.Pressure * Weakness;
		HoldTension -= DefenderInput.bBreathePressed ? HoldEscapePerPress : 0.0f;
		HoldTension = std::clamp(HoldTension, 0.0f, 1.0f);

		if (HoldTension >= 1.0f)
		{
			Referee.TapOut(Defender);
		}
		else if (HoldTension <= 0.0f || Fighters[Attacker].StateTicks >= MaxHoldTicks)
		{
			CombatEvents.push_back({ ECombatEvent::HoldEscaped, Defender });
			ReleaseGroundwork(Attacker);
		}
	}

	void FWrestlingMatch::ReleaseGroundwork(int32_t Attacker)
	{
		// The defender recovers first, so escaping is worth something.
		SetState(Attacker, EFighterState::Staggered, GetUpTicks + 12);
		SetState(OpponentOf(Attacker), EFighterState::GettingUp, GetUpTicks);
	}
}
