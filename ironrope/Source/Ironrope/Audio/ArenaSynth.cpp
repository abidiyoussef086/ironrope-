#include "Audio/ArenaSynth.h"

#include <algorithm>
#include <cmath>

namespace
{
	constexpr float TwoPi = 6.28318531f;
	constexpr size_t MaxCues = 16;

	/** 1 at the start, falling to about a third after this many seconds. */
	float Fade(float Time, float Seconds)
	{
		return Time < 0.0f ? 0.0f : std::exp(-Time / Seconds);
	}

	/** A drum-like tone that drops from one pitch to another. */
	float Thump(float Time, float StartHz, float EndHz, float DropSeconds)
	{
		const float Cycles = EndHz * Time + (StartHz - EndHz) * DropSeconds * (1.0f - std::exp(-Time / DropSeconds));
		return std::sin(TwoPi * Cycles);
	}

	float RingBell(float Time)
	{
		if (Time < 0.0f)
		{
			return 0.0f;
		}
		// Uneven overtones are what make metal sound like metal. Higher ones die sooner.
		constexpr std::array<std::array<float, 3>, 6> Partials = { {
			{ 620.0f, 0.50f, 1.10f }, { 1242.0f, 0.38f, 0.85f }, { 1705.0f, 0.30f, 0.60f },
			{ 2310.0f, 0.22f, 0.42f }, { 3380.0f, 0.15f, 0.25f }, { 4730.0f, 0.10f, 0.12f },
		} };
		float Sum = 0.0f;
		for (const std::array<float, 3>& Partial : Partials)
		{
			Sum += std::sin(TwoPi * Partial[0] * Time) * Partial[1] * Fade(Time, Partial[2]);
		}
		return Sum * std::min(1.0f, Time * 900.0f) * 0.45f;
	}

	float GetCueSeconds(ESoundCue Cue)
	{
		switch (Cue)
		{
		case ESoundCue::Strike: return 0.35f;
		case ESoundCue::Throw: return 1.2f;
		case ESoundCue::Knockdown: return 0.8f;
		case ESoundCue::Reversal: return 0.4f;
		case ESoundCue::HoldStart: return 0.5f;
		case ESoundCue::PinCount: return 0.4f;
		case ESoundCue::Bell: return 4.0f;
		case ESoundCue::FinalBell: return 5.0f;
		default: return 0.25f;
		}
	}
}

void FArenaSynth::FBandPass::Set(float Frequency, float Width, float InSampleRate)
{
	const float Omega = TwoPi * std::min(Frequency, InSampleRate * 0.45f) / InSampleRate;
	const float Alpha = std::sin(Omega) * Width / (2.0f * Frequency);
	Gain = Alpha / (1.0f + Alpha);
	Feedback1 = 2.0f * std::cos(Omega) / (1.0f + Alpha);
	Feedback2 = -(1.0f - Alpha) / (1.0f + Alpha);
}

float FArenaSynth::FBandPass::Process(float Input)
{
	const float Output = Gain * (Input - Input2) + Feedback1 * Output1 + Feedback2 * Output2;
	Input2 = Input1;
	Input1 = Input;
	Output2 = Output1;
	Output1 = Output;
	return Output;
}

FArenaSynth::FArenaSynth(float InSampleRate)
	: SampleRate(InSampleRate)
	, SecondsPerSample(1.0f / InSampleRate)
{
	Cues.reserve(MaxCues);
	for (std::array<FBandPass, 5>& Bands : CrowdBands)
	{
		Bands[0].Set(720.0f, 160.0f, SampleRate);
		Bands[1].Set(1180.0f, 220.0f, SampleRate);
		Bands[2].Set(2600.0f, 500.0f, SampleRate);
		Bands[3].Set(380.0f, 420.0f, SampleRate);
		Bands[4].Set(1900.0f, 2600.0f, SampleRate);
	}
	for (FCrowdVoice& Voice : Crowd)
	{
		Voice.Pan = 0.5f + 0.5f * Noise();
	}
}

float FArenaSynth::Noise()
{
	RandomState ^= RandomState << 13;
	RandomState ^= RandomState >> 17;
	RandomState ^= RandomState << 5;
	return static_cast<float>(RandomState >> 8) / 8388608.0f - 1.0f;
}

void FArenaSynth::Play(ESoundCue Cue)
{
	if (Cues.size() >= MaxCues)
	{
		Cues.erase(Cues.begin());
	}
	FCueVoice Voice;
	Voice.Cue = Cue;
	// No two hits sound identical.
	Voice.Pitch = 1.0f + 0.1f * Noise();
	Voice.Band.Set(900.0f * Voice.Pitch, 900.0f, SampleRate);
	Cues.push_back(Voice);
}

float FArenaSynth::RenderCue(FCueVoice& Voice)
{
	const float Time = Voice.Time;
	const float Hiss = Noise();
	Voice.Smoothed += (Hiss - Voice.Smoothed) * 0.06f;

	switch (Voice.Cue)
	{
	case ESoundCue::Strike:
		return Voice.Band.Process(Hiss) * Fade(Time, 0.022f) * 1.9f
			+ Thump(Time, 210.0f * Voice.Pitch, 85.0f, 0.02f) * Fade(Time, 0.055f) * 0.55f;

	case ESoundCue::Throw:
		// A deep boom, the slap of the canvas, then the boards settling.
		return Thump(Time, 130.0f * Voice.Pitch, 44.0f, 0.05f) * Fade(Time, 0.24f) * 0.85f
			+ Voice.Band.Process(Hiss) * Fade(Time, 0.035f) * 1.6f
			+ Voice.Smoothed * Fade(Time, 0.16f) * 1.2f
			+ Thump(Time - 0.09f, 190.0f, 150.0f, 0.03f) * Fade(Time - 0.09f, 0.07f) * 0.25f;

	case ESoundCue::Knockdown:
		return Thump(Time, 105.0f * Voice.Pitch, 50.0f, 0.04f) * Fade(Time, 0.15f) * 0.6f
			+ Voice.Smoothed * Fade(Time, 0.09f) * 1.0f;

	case ESoundCue::Reversal:
		Voice.Band.Set(500.0f + 5200.0f * Time, 700.0f, SampleRate);
		return Voice.Band.Process(Hiss) * std::sin(std::min(1.0f, Time / 0.3f) * TwoPi * 0.5f) * 1.7f;

	case ESoundCue::HoldStart:
		return Voice.Smoothed * Fade(Time, 0.12f) * 1.3f
			+ Thump(Time, 90.0f, 60.0f, 0.05f) * Fade(Time, 0.1f) * 0.35f;

	case ESoundCue::PinCount:
		return Voice.Band.Process(Hiss) * Fade(Time, 0.03f) * 2.2f
			+ Thump(Time, 160.0f, 72.0f, 0.03f) * Fade(Time, 0.09f) * 0.7f;

	case ESoundCue::Bell:
		return RingBell(Time);

	case ESoundCue::FinalBell:
		return (RingBell(Time) + RingBell(Time - 0.32f) + RingBell(Time - 0.64f)) * 0.75f;

	case ESoundCue::MenuMove:
		return std::sin(TwoPi * 660.0f * Time) * Fade(Time, 0.03f) * 0.2f;

	case ESoundCue::MenuConfirm:
		return std::sin(TwoPi * (Time < 0.07f ? 660.0f : 990.0f) * Time) * Fade(Time, 0.08f) * 0.25f;

	default:
		return 0.0f;
	}
}

void FArenaSynth::RenderCrowd(float& Left, float& Right)
{
	// The roar rises quickly and dies slowly, like a real crowd.
	const float Speed = TargetExcitement > Excitement ? 9.0f : 1.6f;
	Excitement += (TargetExcitement - Excitement) * Speed * SecondsPerSample;

	float Voices[2] = {};
	for (FCrowdVoice& Voice : Crowd)
	{
		Voice.SecondsLeft -= SecondsPerSample;
		if (Voice.SecondsLeft <= 0.0f)
		{
			const float Chance = 0.5f + 0.5f * Noise();
			Voice.TargetLoudness = Chance < 0.35f + 0.6f * Excitement ? 0.3f + 0.7f * Excitement : 0.0f;
			Voice.SecondsLeft = 0.15f + 0.45f * std::abs(Noise()) + 0.8f * Excitement;
			Voice.Frequency = 175.0f * (1.0f + 0.45f * Noise()) * (1.0f + 0.5f * Excitement);
		}
		Voice.Loudness += (Voice.TargetLoudness - Voice.Loudness) * 14.0f * SecondsPerSample;
		Voice.Phase += Voice.Frequency * SecondsPerSample;
		Voice.Phase -= std::floor(Voice.Phase);

		const float Buzz = (Voice.Phase * 2.0f - 1.0f) * Voice.Loudness;
		Voices[0] += Buzz * (1.0f - Voice.Pan);
		Voices[1] += Buzz * Voice.Pan;
	}

	float* const Outputs[2] = { &Left, &Right };
	for (size_t Ear = 0; Ear < 2; ++Ear)
	{
		std::array<FBandPass, 5>& Bands = CrowdBands[Ear];
		const float Call = Voices[Ear] * 0.16f;
		const float Hiss = Noise();
		const float Vowel = Bands[0].Process(Call) + 0.7f * Bands[1].Process(Call) + 0.35f * Bands[2].Process(Call);
		const float Rumble = Bands[3].Process(Hiss) * (0.16f + 0.06f * Excitement);
		const float Air = Bands[4].Process(Hiss) * (0.03f + 0.115f * Excitement);
		*Outputs[Ear] = Vowel * (0.9f + 0.35f * Excitement) + Rumble + Air;
	}
}

void FArenaSynth::Render(float* OutSamples, int32_t NumFrames)
{
	for (int32_t Frame = 0; Frame < NumFrames; ++Frame)
	{
		float Left = 0.0f;
		float Right = 0.0f;
		RenderCrowd(Left, Right);

		float Center = 0.0f;
		for (FCueVoice& Voice : Cues)
		{
			Center += RenderCue(Voice);
			Voice.Time += SecondsPerSample;
		}
		std::erase_if(Cues, [](const FCueVoice& Voice) { return Voice.Time > GetCueSeconds(Voice.Cue); });

		// Soft limiting: loud moments squash together instead of crackling.
		OutSamples[Frame * 2] = std::tanh(Left + Center * 0.8f);
		OutSamples[Frame * 2 + 1] = std::tanh(Right + Center * 0.8f);
	}
}
