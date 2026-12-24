#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** Surfaces made by Tools/Unreal/build_materials.py. */
enum class ESurface : uint8
{
	Skin,
	Canvas,
	Gloss,
	Led,
	Crowd,
};

/** Builds placeholder scenery from the engine's basic shapes, so the project needs no binary assets. */
namespace PlaceholderArt
{
	UStaticMesh* GetCube();
	UStaticMesh* GetSphere();
	UStaticMesh* GetCylinder();

	/** Uses the engine's plain material when the project materials have not been built yet. */
	UMaterialInstanceDynamic* MakeMaterial(UObject* Outer, ESurface Surface, const FLinearColor& Color);

	/** Adds a mesh to a spawned actor. Size is in centimeters. */
	UStaticMeshComponent* AddMesh(USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInstanceDynamic* Material,
		const FVector& Location, const FVector& Size, const FRotator& Rotation = FRotator::ZeroRotator);
}
