#pragma once

#include "Camera/CameraActor.h"

#include "MatchCameraActor.generated.h"

/** Broadcast-style camera. It never orbits, so "up" on the controls always means the same direction. */
UCLASS(NotBlueprintable)
class AMatchCameraActor : public ACameraActor
{
	GENERATED_BODY()

public:
	AMatchCameraActor();

	/** Tightness is 0 for a wide shot, 1 for a close one. */
	void Frame(const FVector& FighterA, const FVector& FighterB, float Tightness, float DeltaSeconds);

	/** Shows both wrestlers head to toe, leaving the bottom of the screen free for their cards. */
	void FrameLineup(const FVector& FighterA, const FVector& FighterB, float DeltaSeconds);

	void Shake(float Strength);

private:
	void MoveToward(const FVector& Focus, float Distance, float DeltaSeconds);

	FVector SmoothFocus = FVector(0.0, 0.0, 170.0);
	float SmoothDistance = 1000.0f;
	float ShakeStrength = 0.0f;
	float ShakeTime = 0.0f;
};
