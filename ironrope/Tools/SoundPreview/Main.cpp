#include "Audio/ArenaSynth.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>

// Writes every game sound to sounds.wav, so they can be heard and tuned without Unreal.
// Fails if any sound is silent or clips, which makes it a test as well.
namespace
{
	constexpr int32_t SampleRate = 48000;

	void WriteNumber(std::FILE* File, uint32_t Value, int Bytes)
	{
		for (int Byte = 0; Byte < Bytes; ++Byte)
		{
			std::fputc(static_cast<int>((Value >> (8 * Byte)) & 0xFFu), File);
		}
	}

	bool WriteWav(const char* Path, const std::vector<float>& Samples)
	{
		std::FILE* const File = std::fopen(Path, "wb");
		if (!File)
		{
			return false;
		}
		const uint32_t DataBytes = static_cast<uint32_t>(Samples.size() * 2);
		std::fputs("RIFF", File);
		WriteNumber(File, 36 + DataBytes, 4);
		std::fputs("WAVEfmt ", File);
		WriteNumber(File, 16, 4);
		WriteNumber(File, 1, 2);
		WriteNumber(File, 2, 2);
		WriteNumber(File, SampleRate, 4);
		WriteNumber(File, SampleRate * 4, 4);
		WriteNumber(File, 4, 2);
		WriteNumber(File, 16, 2);
		std::fputs("data", File);
		WriteNumber(File, DataBytes, 4);
		for (const float Sample : Samples)
		{
			WriteNumber(File, static_cast<uint32_t>(static_cast<int32_t>(Sample * 32767.0f)), 2);
		}
		return std::fclose(File) == 0;
	}
}

int main(int NumArguments, char** Arguments)
{
	const char* const Names[] = { "Strike", "Throw", "Knockdown", "Reversal", "HoldStart", "PinCount", "Bell", "FinalBell", "MenuMove", "MenuConfirm" };
	static_assert(std::size(Names) == static_cast<size_t>(ESoundCue::Count));

	FArenaSynth Synth(static_cast<float>(SampleRate));
	std::vector<float> All;
	bool bPassed = true;

	const auto Listen = [&](const char* Name, float Seconds, float MinimumPeak)
	{
		std::vector<float> Samples(static_cast<size_t>(Seconds * SampleRate) * 2);
		Synth.Render(Samples.data(), static_cast<int32_t>(Samples.size() / 2));
		float Peak = 0.0f;
		double Energy = 0.0;
		for (const float Sample : Samples)
		{
			Peak = std::max(Peak, std::abs(Sample));
			Energy += static_cast<double>(Sample) * Sample;
		}
		const bool bGood = Peak >= MinimumPeak && Peak < 0.99f;
		std::printf("[%s] %-12s peak %.2f  average %.3f\n", bGood ? "PASS" : "FAIL", Name, Peak, std::sqrt(Energy / static_cast<double>(Samples.size())));
		bPassed = bPassed && bGood;
		All.insert(All.end(), Samples.begin(), Samples.end());
	};

	Listen("Quiet crowd", 4.0f, 0.02f);
	for (size_t Cue = 0; Cue < std::size(Names); ++Cue)
	{
		Synth.Play(static_cast<ESoundCue>(Cue));
		Listen(Names[Cue], Cue == static_cast<size_t>(ESoundCue::Bell) || Cue == static_cast<size_t>(ESoundCue::FinalBell) ? 3.0f : 1.2f, 0.12f);
	}
	Synth.SetExcitement(1.0f);
	Listen("Crowd roar", 4.0f, 0.15f);
	Synth.SetExcitement(0.0f);
	Listen("Settling", 3.0f, 0.02f);

	if (!WriteWav(NumArguments > 1 ? Arguments[1] : "sounds.wav", All))
	{
		std::printf("Could not write the WAV file\n");
		return 1;
	}
	return bPassed ? 0 : 1;
}
