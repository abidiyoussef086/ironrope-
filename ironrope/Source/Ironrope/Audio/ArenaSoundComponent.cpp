#include "Audio/ArenaSoundComponent.h"

#include "Audio/ArenaSynth.h"

#include <atomic>

/** Runs on the audio thread. The game thread only reaches it through PlayCue and SetExcitement. */
class FArenaSoundGenerator : public ISoundGenerator
{
public:
	explicit FArenaSoundGenerator(float SampleRate)
		: Synth(SampleRate)
	{
	}

	void PlayCue(ESoundCue Cue)
	{
		SynthCommand([this, Cue]() { Synth.Play(Cue); });
	}

	void SetExcitement(float InExcitement)
	{
		Excitement.store(InExcitement, std::memory_order_relaxed);
	}

	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override
	{
		Synth.SetExcitement(Excitement.load(std::memory_order_relaxed));
		Synth.Render(OutAudio, NumSamples / 2);
		return NumSamples;
	}

private:
	FArenaSynth Synth;
	std::atomic<float> Excitement = 0.0f;
};

UArenaSoundComponent::UArenaSoundComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// The mix is already stereo, so it plays as is rather than from a point in the world.
	bAllowSpatialization = false;
}

bool UArenaSoundComponent::Init(int32& SampleRate)
{
	NumChannels = 2;
	Generator = MakeShared<FArenaSoundGenerator, ESPMode::ThreadSafe>(static_cast<float>(SampleRate));
	return true;
}

ISoundGeneratorPtr UArenaSoundComponent::CreateSoundGenerator(const FSoundGeneratorInitParams& InParams)
{
	return Generator;
}

void UArenaSoundComponent::PlayCue(ESoundCue Cue)
{
	if (Generator)
	{
		Generator->PlayCue(Cue);
	}
}

void UArenaSoundComponent::SetExcitement(float Excitement)
{
	if (Generator)
	{
		Generator->SetExcitement(Excitement);
	}
}
