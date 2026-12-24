#pragma once

#include "Components/SynthComponent.h"

#include "ArenaSoundComponent.generated.h"

class FArenaSoundGenerator;
enum class ESoundCue : uint8_t;

/** Plays the sounds made by FArenaSynth through Unreal's audio mixer. Silent when there is no audio device. */
UCLASS(NotBlueprintable)
class UArenaSoundComponent : public USynthComponent
{
	GENERATED_BODY()

public:
	UArenaSoundComponent(const FObjectInitializer& ObjectInitializer);

	void PlayCue(ESoundCue Cue);

	/** 0 is a murmur, 1 is a roar. */
	void SetExcitement(float Excitement);

protected:
	virtual bool Init(int32& SampleRate) override;
	virtual ISoundGeneratorPtr CreateSoundGenerator(const FSoundGeneratorInitParams& InParams) override;

private:
	TSharedPtr<FArenaSoundGenerator, ESPMode::ThreadSafe> Generator;
};
