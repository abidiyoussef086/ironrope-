#include "Fighter/WrestlerPose.h"

#include <algorithm>
#include <cmath>

using namespace Ironrope;

namespace
{
	/** 0 to 1 through the current state. */
	float GetProgress(const FFighter& Fighter)
	{
		return Fighter.StateLength > 0
			? std::min(1.0f, static_cast<float>(Fighter.StateTicks) / static_cast<float>(Fighter.StateLength))
			: 0.0f;
	}

	void SetBoth(float (&Joint)[2], float Value)
	{
		Joint[0] = Value;
		Joint[1] = Value;
	}

	void PoseLocomotion(FWrestlerPose& Pose, const FFighter& Fighter, float Time, float MoveSpeed)
	{
		if (MoveSpeed < 20.0f)
		{
			const float Breath = std::sin(Time * 2.6f);
			Pose.PelvisHeight = 92.0f + Breath;
			Pose.TorsoPitch = -14.0f - Breath;
			Pose.LegPitch[0] = 24.0f;
			Pose.LegPitch[1] = -14.0f;
			SetBoth(Pose.LegSpread, 13.0f);
			Pose.Knee[0] = -30.0f;
			Pose.Knee[1] = -18.0f;
			return;
		}

		const float Stride = Fighter.bRunning ? 46.0f : 27.0f;
		const float Swing = std::sin(Time * (Fighter.bRunning ? 14.0f : 9.0f));
		Pose.TorsoPitch = Fighter.bRunning ? -20.0f : -8.0f;
		Pose.PelvisHeight = 94.0f - std::abs(Swing) * 4.0f;
		for (int32_t Side = 0; Side < 2; ++Side)
		{
			const float Phase = Side == 0 ? Swing : -Swing;
			Pose.LegPitch[Side] = Phase * Stride;
			Pose.Knee[Side] = -12.0f - std::max(0.0f, -Phase) * Stride;
			Pose.ArmPitch[Side] = 12.0f - Phase * Stride;
		}
	}

	void PoseLying(FWrestlerPose& Pose)
	{
		Pose.PelvisHeight = 17.0f;
		Pose.BodyPitch = 88.0f;
		SetBoth(Pose.ArmPitch, 12.0f);
		SetBoth(Pose.ArmSpread, 55.0f);
		SetBoth(Pose.Elbow, 25.0f);
		Pose.LegPitch[0] = 28.0f;
		Pose.LegPitch[1] = 0.0f;
		Pose.Knee[0] = -50.0f;
		Pose.Knee[1] = -4.0f;
	}

	void PoseHold(FWrestlerPose& Pose, EHold Hold, bool bAttacker, float Time)
	{
		const float Strain = std::sin(Time * 16.0f) * 2.5f;
		if (!bAttacker)
		{
			PoseLying(Pose);
			switch (Hold)
			{
			case EHold::RearChoke:
				Pose.BodyPitch = 40.0f + Strain;
				Pose.PelvisHeight = 20.0f;
				SetBoth(Pose.LegPitch, 58.0f);
				SetBoth(Pose.Knee, -34.0f);
				SetBoth(Pose.ArmPitch, 120.0f);
				SetBoth(Pose.Elbow, 100.0f);
				break;
			case EHold::ArmBar:
				Pose.ArmPitch[1] = 85.0f + Strain;
				Pose.ArmSpread[1] = 20.0f;
				Pose.Elbow[1] = 0.0f;
				break;
			case EHold::LegLock:
				Pose.LegPitch[1] = 70.0f + Strain;
				Pose.Knee[1] = -70.0f;
				break;
			default:
				Pose.BodyPitch = -62.0f + Strain;
				Pose.PelvisHeight = 26.0f;
				Pose.TorsoPitch = 34.0f + Strain;
				break;
			}
			return;
		}

		Pose.PelvisHeight = 34.0f;
		SetBoth(Pose.LegPitch, 62.0f);
		SetBoth(Pose.Knee, -118.0f);
		SetBoth(Pose.LegSpread, 24.0f);
		SetBoth(Pose.ArmPitch, 74.0f + Strain);
		SetBoth(Pose.Elbow, Hold == EHold::RearChoke ? 105.0f : 48.0f);
		Pose.TorsoPitch = Hold == EHold::RearChoke ? -8.0f : 16.0f + Strain;
		if (Hold == EHold::BackStretch)
		{
			Pose.PelvisHeight = 62.0f;
			SetBoth(Pose.LegPitch, 34.0f);
			SetBoth(Pose.Knee, -76.0f);
		}
	}
}

void FWrestlerPose::BlendToward(const FWrestlerPose& Target, float Alpha)
{
	const auto Blend = [Alpha](float& Value, float Goal) { Value += (Goal - Value) * Alpha; };
	Blend(PelvisHeight, Target.PelvisHeight);
	Blend(BodyPitch, Target.BodyPitch);
	Blend(TorsoPitch, Target.TorsoPitch);
	Blend(TorsoYaw, Target.TorsoYaw);
	for (int32_t Side = 0; Side < 2; ++Side)
	{
		Blend(ArmPitch[Side], Target.ArmPitch[Side]);
		Blend(ArmSpread[Side], Target.ArmSpread[Side]);
		Blend(Elbow[Side], Target.Elbow[Side]);
		Blend(LegPitch[Side], Target.LegPitch[Side]);
		Blend(LegSpread[Side], Target.LegSpread[Side]);
		Blend(Knee[Side], Target.Knee[Side]);
	}
}

FWrestlerPose GetWrestlerPose(const FFighter& Fighter, EHold ActiveHold, float TimeSeconds, float MoveSpeed)
{
	FWrestlerPose Pose;
	const float Progress = GetProgress(Fighter);
	const float Beat = std::sin(TimeSeconds * 9.0f);

	switch (Fighter.State)
	{
	case EFighterState::Free:
		PoseLocomotion(Pose, Fighter, TimeSeconds, MoveSpeed);
		break;

	case EFighterState::Striking:
	{
		// Alternate arms through a combo. Wind up, snap out, recover.
		const int32_t Arm = Fighter.ComboHits % 2;
		const bool bWindUp = Progress < 0.25f;
		const bool bExtended = !bWindUp && Progress < 0.6f;
		const float Turn = Arm == 0 ? 1.0f : -1.0f;
		Pose.LegPitch[0] = 28.0f;
		Pose.LegPitch[1] = -22.0f;
		Pose.TorsoPitch = -12.0f;
		Pose.TorsoYaw = (bWindUp ? -28.0f : bExtended ? 34.0f : 6.0f) * Turn;
		Pose.ArmPitch[Arm] = bWindUp ? -20.0f : bExtended ? 94.0f : 50.0f;
		Pose.Elbow[Arm] = bWindUp ? 110.0f : bExtended ? 4.0f : 70.0f;
		if (Fighter.bRunningStrike && bExtended)
		{
			Pose.ArmSpread[Arm] = 80.0f;
			Pose.ArmPitch[Arm] = 60.0f;
		}
		break;
	}

	case EFighterState::Grappling:
		Pose.TorsoPitch = -30.0f;
		Pose.PelvisHeight = 86.0f;
		SetBoth(Pose.ArmPitch, 100.0f);
		SetBoth(Pose.ArmSpread, 24.0f);
		SetBoth(Pose.Elbow, 24.0f);
		Pose.LegPitch[0] = 36.0f;
		Pose.LegPitch[1] = -26.0f;
		Pose.Knee[0] = -40.0f;
		break;

	case EFighterState::Throwing:
		Pose.PelvisHeight = Progress < 0.35f ? 76.0f : 92.0f;
		Pose.TorsoPitch = Progress < 0.35f ? -34.0f : Progress < 0.7f ? 18.0f : -46.0f;
		SetBoth(Pose.ArmPitch, Progress < 0.35f ? 70.0f : Progress < 0.7f ? 165.0f : 80.0f);
		SetBoth(Pose.Elbow, 28.0f);
		SetBoth(Pose.LegSpread, 18.0f);
		break;

	case EFighterState::BeingThrown:
		PoseLying(Pose);
		Pose.BodyPitch = 88.0f * std::min(1.0f, Progress * 2.0f);
		Pose.PelvisHeight = 96.0f - 79.0f * Progress;
		SetBoth(Pose.LegPitch, 40.0f);
		break;

	case EFighterState::Staggered:
		Pose.TorsoPitch = 20.0f;
		Pose.TorsoYaw = 16.0f;
		SetBoth(Pose.ArmPitch, -12.0f);
		SetBoth(Pose.ArmSpread, 38.0f);
		SetBoth(Pose.Elbow, 34.0f);
		Pose.LegPitch[1] = -26.0f;
		break;

	case EFighterState::Down:
	case EFighterState::Pinned:
		PoseLying(Pose);
		break;

	case EFighterState::GettingUp:
		Pose.PelvisHeight = 44.0f + 48.0f * Progress;
		Pose.TorsoPitch = -52.0f * (1.0f - Progress);
		Pose.LegPitch[0] = 82.0f * (1.0f - Progress);
		Pose.Knee[0] = -92.0f * (1.0f - Progress);
		Pose.LegPitch[1] = -8.0f;
		Pose.Knee[1] = -84.0f * (1.0f - Progress);
		break;

	case EFighterState::Taunting:
	case EFighterState::Celebrating:
		Pose.PelvisHeight = 95.0f;
		Pose.TorsoPitch = 9.0f;
		SetBoth(Pose.ArmPitch, 150.0f + Beat * 12.0f);
		SetBoth(Pose.ArmSpread, 34.0f);
		SetBoth(Pose.Elbow, 26.0f);
		SetBoth(Pose.LegSpread, 15.0f);
		break;

	case EFighterState::Breathing:
		Pose.PelvisHeight = 84.0f;
		Pose.TorsoPitch = -46.0f + Beat * 5.0f;
		SetBoth(Pose.ArmPitch, 58.0f);
		SetBoth(Pose.Elbow, 14.0f);
		SetBoth(Pose.LegPitch, 24.0f);
		SetBoth(Pose.Knee, -44.0f);
		break;

	case EFighterState::Climbing:
		Pose.TorsoPitch = -34.0f;
		SetBoth(Pose.ArmPitch, 84.0f);
		Pose.LegPitch[0] = 76.0f;
		Pose.Knee[0] = -84.0f;
		break;

	case EFighterState::Pinning:
		Pose.PelvisHeight = 36.0f;
		Pose.BodyPitch = -58.0f;
		SetBoth(Pose.ArmPitch, 62.0f);
		SetBoth(Pose.ArmSpread, 42.0f);
		SetBoth(Pose.Elbow, 34.0f);
		SetBoth(Pose.LegPitch, 8.0f);
		SetBoth(Pose.Knee, -34.0f);
		break;

	case EFighterState::ApplyingHold:
		PoseHold(Pose, ActiveHold, true, TimeSeconds);
		break;

	case EFighterState::InHold:
		PoseHold(Pose, ActiveHold, false, TimeSeconds);
		break;
	}
	return Pose;
}
