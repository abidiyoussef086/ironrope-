#include "Rendering/PlaceholderArt.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/Package.h"

namespace
{
	/** The engine's basic shapes are 100 cm across. */
	constexpr double BasicShapeSize = 100.0;

	const TCHAR* GetSurfacePath(ESurface Surface)
	{
		switch (Surface)
		{
		case ESurface::Skin: return TEXT("/Game/Generated/M_Skin.M_Skin");
		case ESurface::Canvas: return TEXT("/Game/Generated/M_Canvas.M_Canvas");
		case ESurface::Gloss: return TEXT("/Game/Generated/M_Gloss.M_Gloss");
		case ESurface::Led: return TEXT("/Game/Generated/M_Led.M_Led");
		case ESurface::Crowd: return TEXT("/Game/Generated/M_Crowd.M_Crowd");
		}
		return TEXT("");
	}
}

UStaticMesh* PlaceholderArt::GetCube()
{
	return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
}

UStaticMesh* PlaceholderArt::GetSphere()
{
	return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
}

UStaticMesh* PlaceholderArt::GetCylinder()
{
	return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
}

UMaterialInstanceDynamic* PlaceholderArt::MakeMaterial(UObject* Outer, ESurface Surface, const FLinearColor& Color)
{
	const FSoftObjectPath Path(GetSurfacePath(Surface));
	UMaterialInterface* Parent = nullptr;
	if (FPackageName::DoesPackageExist(Path.GetLongPackageName()))
	{
		Parent = Cast<UMaterialInterface>(Path.TryLoad());
	}
	if (!Parent)
	{
		Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}

	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Parent, Outer);
	Material->SetVectorParameterValue(TEXT("Color"), Color);
	return Material;
}

UStaticMeshComponent* PlaceholderArt::AddMesh(USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInstanceDynamic* Material,
	const FVector& Location, const FVector& Size, const FRotator& Rotation)
{
	UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(Parent->GetOwner());
	Component->SetMobility(EComponentMobility::Movable);
	Component->SetupAttachment(Parent);
	Component->SetStaticMesh(Mesh);
	Component->SetMaterial(0, Material);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetRelativeLocationAndRotation(Location, Rotation);
	Component->SetRelativeScale3D(Size / BasicShapeSize);
	Component->RegisterComponent();
	return Component;
}
