#pragma once

#include "GameFramework/Actor.h"

#include "ArenaActor.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class USpotLightComponent;
struct FPromotionDefinition;

/** The ring, stands, crowd and lights. Built from basic shapes until real art replaces it. */
UCLASS(NotBlueprintable)
class AArenaActor : public AActor
{
	GENERATED_BODY()

public:
	/** Height of the canvas above the arena floor. */
	static constexpr float RingHeight = 100.0f;

	AArenaActor();

	virtual void Tick(float DeltaSeconds) override;

	void Build();

	/** Recolors canvas, LEDs and moving lights. */
	void Dress(const FPromotionDefinition& Promotion);

	/** Makes the crowd jump and the lights flare, then settle. Strength is 0 to 1. */
	void Excite(float Strength);
	float GetExcitement() const { return Excitement; }

private:
	void BuildRing();
	void BuildStands();
	void BuildLights();
	USpotLightComponent* AddSpotLight(const FVector& Location, const FVector& Target, float Lumens, float ConeAngle);

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CanvasMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ApronMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PrimaryLedMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> AccentLedMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CrowdMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CrowdHeadMaterial;

	UPROPERTY()
	TArray<TObjectPtr<USpotLightComponent>> MovingLights;

	float Excitement = 0.0f;
	float LightTime = 0.0f;
};
