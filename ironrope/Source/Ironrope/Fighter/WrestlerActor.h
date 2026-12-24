#pragma once

#include "Fighter/WrestlerPose.h"
#include "GameFramework/Actor.h"
#include "Roster/RosterSettings.h"

#include "WrestlerActor.generated.h"

/** Draws one simulated fighter. Holds no gameplay state of its own. */
UCLASS(NotBlueprintable)
class AWrestlerActor : public AActor
{
	GENERATED_BODY()

public:
	AWrestlerActor();

	void Build(const FWrestlerDefinition& InDefinition);

	/** Alpha is how far to draw between the previous and current simulation ticks. */
	void Show(const Ironrope::FFighter& Previous, const Ironrope::FFighter& Current, Ironrope::EHold ActiveHold, float Alpha, float DeltaSeconds);

	const FWrestlerDefinition& GetDefinition() const { return Definition; }

private:
	USceneComponent* AddJoint(USceneComponent* Parent, const FVector& Location);
	void ApplyPose();

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TObjectPtr<USceneComponent> Pelvis;

	UPROPERTY()
	TObjectPtr<USceneComponent> Chest;

	UPROPERTY()
	TObjectPtr<USceneComponent> Shoulders[2];

	UPROPERTY()
	TObjectPtr<USceneComponent> Elbows[2];

	UPROPERTY()
	TObjectPtr<USceneComponent> Hips[2];

	UPROPERTY()
	TObjectPtr<USceneComponent> Knees[2];

	FWrestlerDefinition Definition;
	FWrestlerPose Pose;
	float AnimationTime = 0.0f;
};
