#include "Match/MatchCameraActor.h"

#include "Camera/CameraComponent.h"

AMatchCameraActor::AMatchCameraActor()
{
	UCameraComponent* Lens = GetCameraComponent();
	Lens->SetFieldOfView(42.0f);
	Lens->bConstrainAspectRatio = false;

	FPostProcessSettings& Grade = Lens->PostProcessSettings;
	// The key lights put roughly 1,300 lux on the canvas, which needs an exposure near EV 8.4.
	// A narrow range stops the dark stands from washing out the ring.
	Grade.bOverride_AutoExposureMinBrightness = true;
	Grade.AutoExposureMinBrightness = 7.8f;
	Grade.bOverride_AutoExposureMaxBrightness = true;
	Grade.AutoExposureMaxBrightness = 9.0f;
	Grade.bOverride_BloomIntensity = true;
	Grade.BloomIntensity = 0.65f;
	Grade.bOverride_VignetteIntensity = true;
	Grade.VignetteIntensity = 0.45f;
	Grade.bOverride_FilmGrainIntensity = true;
	Grade.FilmGrainIntensity = 0.12f;
	Grade.bOverride_MotionBlurAmount = true;
	Grade.MotionBlurAmount = 0.25f;
	Grade.bOverride_ColorContrast = true;
	Grade.ColorContrast = FVector4(1.08, 1.08, 1.08, 1.0);
	Grade.bOverride_ColorSaturation = true;
	Grade.ColorSaturation = FVector4(1.08, 1.08, 1.08, 1.0);

	// Soft background crowd. The focus distance follows the fighters in Frame().
	Grade.bOverride_DepthOfFieldFstop = true;
	Grade.DepthOfFieldFstop = 2.8f;
	Grade.bOverride_DepthOfFieldFocalDistance = true;
}

void AMatchCameraActor::Shake(float Strength)
{
	ShakeStrength = FMath::Max(ShakeStrength, Strength);
}

void AMatchCameraActor::Frame(const FVector& FighterA, const FVector& FighterB, float Tightness, float DeltaSeconds)
{
	const FVector Focus = (FighterA + FighterB) * 0.5 + FVector(0.0, 0.0, 75.0);
	const float Spread = static_cast<float>((FighterA - FighterB).Size2D());
	const float Distance = FMath::Clamp(620.0f + Spread * 0.95f, 620.0f, 1350.0f) * FMath::Lerp(1.0f, 0.68f, Tightness);
	MoveToward(Focus, Distance, DeltaSeconds);
}

void AMatchCameraActor::FrameLineup(const FVector& FighterA, const FVector& FighterB, float DeltaSeconds)
{
	MoveToward((FighterA + FighterB) * 0.5 + FVector(0.0, 0.0, 68.0), 1080.0f, DeltaSeconds);
}

void AMatchCameraActor::MoveToward(const FVector& Focus, float Distance, float DeltaSeconds)
{
	SmoothFocus = FMath::VInterpTo(SmoothFocus, Focus, DeltaSeconds, 3.5f);
	SmoothDistance = FMath::FInterpTo(SmoothDistance, Distance, DeltaSeconds, 2.5f);

	ShakeTime += DeltaSeconds;
	ShakeStrength = FMath::FInterpTo(ShakeStrength, 0.0f, DeltaSeconds, 7.0f);
	const FVector ShakeOffset(0.0, FMath::Sin(ShakeTime * 71.0f) * ShakeStrength, FMath::Sin(ShakeTime * 93.0f) * ShakeStrength);

	const FVector Direction = FRotator(-17.0, 0.0, 0.0).Vector();
	const FVector Location = SmoothFocus - Direction * SmoothDistance;
	SetActorLocationAndRotation(Location + ShakeOffset, Direction.Rotation());
	GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance = SmoothDistance;
}
