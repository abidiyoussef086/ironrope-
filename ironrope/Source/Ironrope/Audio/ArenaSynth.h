#pragma once

#include <array>
#include <cstdint>
#include <vector>

/** One-off sounds. The crowd is separate: it plays all the time and follows excitement. */
enum class ESoundCue : uint8_t
{
	Strike,
	Throw,
	Knockdown,
	Reversal,
	HoldStart,
	PinCount,
	Bell,
	FinalBell,
	MenuMove,
	MenuConfirm,
	Count,
};

/**
 * Makes every sound in the game from math, so there are no audio files to license.
 * Standard C++ only, which lets Tools/SoundPreview write the sounds to WAV files without Unreal.
 */
class FArenaSynth
{
public:
	explicit FArenaSynth(float InSampleRate);

	void Play(ESoundCue Cue);

	/** 0 is a murmur, 1 is a roar. Changes are smoothed. */
	void SetExcitement(float InExcitement) { TargetExcitement = InExcitement; }

	/** Writes interleaved left and right samples within -1 to 1. */
	void Render(float* OutSamples, int32_t NumFrames);

private:
	/** Lets through a band of frequencies around a center. */
	struct FBandPass
	{
		void Set(float Frequency, float Width, float InSampleRate);
		float Process(float Input);

		float Gain = 0.0f;
		float Feedback1 = 0.0f;
		float Feedback2 = 0.0f;
		float Input1 = 0.0f;
		float Input2 = 0.0f;
		float Output1 = 0.0f;
		float Output2 = 0.0f;
	};

	struct FCueVoice
	{
		ESoundCue Cue = ESoundCue::Strike;
		float Time = 0.0f;
		float Pitch = 1.0f;
		float Smoothed = 0.0f;
		FBandPass Band;
	};

	/** One person in the crowd: a buzzing voice that calls out in bursts. */
	struct FCrowdVoice
	{
		float Phase = 0.0f;
		float Frequency = 150.0f;
		float Loudness = 0.0f;
		float TargetLoudness = 0.0f;
		float SecondsLeft = 0.0f;
		float Pan = 0.5f;
	};

	/** -1 to 1. */
	float Noise();
	float RenderCue(FCueVoice& Voice);
	void RenderCrowd(float& Left, float& Right);

	float SampleRate;
	float SecondsPerSample;
	uint32_t RandomState = 0x1D872B41u;
	float TargetExcitement = 0.0f;
	float Excitement = 0.0f;
	std::vector<FCueVoice> Cues;
	std::array<FCrowdVoice, 28> Crowd;

	/** Per ear: the resonances of an open "aah", then two bands of crowd rumble and air. */
	std::array<std::array<FBandPass, 5>, 2> CrowdBands;
};
