#pragma once

#include "WrestlingMatch.h"

/**
 * Joint angles for the placeholder wrestler, in degrees. Index 0 is left, 1 is right.
 * Positive limb pitch swings forward.
 */
struct FWrestlerPose
{
	float PelvisHeight = 96.0f;

	/** 90 is flat on the back, -90 face down. */
	float BodyPitch = 0.0f;
	float TorsoPitch = 0.0f;
	float TorsoYaw = 0.0f;
	float ArmPitch[2] = { 35.0f, 35.0f };
	float ArmSpread[2] = { 14.0f, 14.0f };
	float Elbow[2] = { 75.0f, 75.0f };
	float LegPitch[2] = { 10.0f, -10.0f };
	float LegSpread[2] = { 9.0f, 9.0f };

	/** Negative bends the shin backward. */
	float Knee[2] = { -14.0f, -10.0f };

	void BlendToward(const FWrestlerPose& Target, float Alpha);
};

/** Picks a readable pose for what the fighter is doing. The simulation never depends on it. */
FWrestlerPose GetWrestlerPose(const Ironrope::FFighter& Fighter, Ironrope::EHold ActiveHold, float TimeSeconds, float MoveSpeed);
