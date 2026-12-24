#include "Arena/ArenaActor.h"

#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Promotion/PromotionSettings.h"
#include "Rendering/PlaceholderArt.h"
#include "WrestlingMatch.h"

namespace
{
	const FLinearColor Charcoal(0.018f, 0.018f, 0.022f);
	const FLinearColor Steel(0.32f, 0.33f, 0.36f);

	constexpr int32 NumStandRows = 11;
	constexpr double RowDepth = 95.0;
	constexpr double RowRise = 42.0;
	constexpr double SeatSpacing = 62.0;
	constexpr double StandStart = 760.0;
	constexpr float MovingLightLumens = 8000.0f;
}

AArenaActor::AArenaActor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AArenaActor::Build()
{
	CanvasMaterial = PlaceholderArt::MakeMaterial(this, ESurface::Canvas, FLinearColor::White);
	ApronMaterial = PlaceholderArt::MakeMaterial(this, ESurface::Gloss, FLinearColor::White);
	PrimaryLedMaterial = PlaceholderArt::MakeMaterial(this, ESurface::Led, FLinearColor::White);
	AccentLedMaterial = PlaceholderArt::MakeMaterial(this, ESurface::Led, FLinearColor::White);
	CrowdMaterial = PlaceholderArt::MakeMaterial(this, ESurface::Crowd, FLinearColor(0.12f, 0.11f, 0.13f));
	CrowdHeadMaterial = PlaceholderArt::MakeMaterial(this, ESurface::Crowd, FLinearColor(0.30f, 0.18f, 0.12f));
	CrowdHeadMaterial->SetScalarParameterValue(TEXT("ShirtColors"), 0.0f);

	BuildRing();
	BuildStands();
	BuildLights();
}

void AArenaActor::BuildRing()
{
	using Ironrope::ArenaHalfSize;
	using Ironrope::RingHalfSize;

	UStaticMesh* Cube = PlaceholderArt::GetCube();
	UStaticMesh* Cylinder = PlaceholderArt::GetCylinder();
	UMaterialInstanceDynamic* Floor = PlaceholderArt::MakeMaterial(this, ESurface::Gloss, Charcoal);
	Floor->SetScalarParameterValue(TEXT("Roughness"), 0.16f);
	UMaterialInstanceDynamic* Metal = PlaceholderArt::MakeMaterial(this, ESurface::Gloss, Steel);
	Metal->SetScalarParameterValue(TEXT("Metallic"), 1.0f);

	// Polished floor, so ray-traced reflections have something to show.
	PlaceholderArt::AddMesh(RootComponent, Cube, Floor, FVector(0.0, 0.0, -10.0), FVector(5200.0, 5200.0, 20.0));

	const double RingSize = RingHalfSize * 2.0 + 40.0;
	PlaceholderArt::AddMesh(RootComponent, Cube, ApronMaterial, FVector(0.0, 0.0, RingHeight * 0.5 - 4.0), FVector(RingSize - 6.0, RingSize - 6.0, RingHeight - 8.0));
	PlaceholderArt::AddMesh(RootComponent, Cube, CanvasMaterial, FVector(0.0, 0.0, RingHeight - 4.0), FVector(RingSize, RingSize, 8.0));

	for (int32 Side = 0; Side < 4; ++Side)
	{
		const FRotator Turn(0.0, Side * 90.0, 0.0);
		const auto Place = [&Turn](double Forward, double Right, double Up) { return Turn.RotateVector(FVector(Forward, Right, Up)); };

		PlaceholderArt::AddMesh(RootComponent, Cube, PrimaryLedMaterial, Place(RingSize * 0.5, 0.0, 78.0), FVector(3.0, RingSize - 20.0, 9.0), Turn);
		PlaceholderArt::AddMesh(RootComponent, Cylinder, Metal, Place(RingHalfSize, RingHalfSize, RingHeight + 68.0), FVector(12.0, 12.0, 145.0));

		for (int32 Rope = 0; Rope < 3; ++Rope)
		{
			UMaterialInstanceDynamic* RopeMaterial = Rope == 1 ? AccentLedMaterial : PrimaryLedMaterial;
			PlaceholderArt::AddMesh(RootComponent, Cylinder, RopeMaterial,
				Place(RingHalfSize, 0.0, RingHeight + 45.0 + Rope * 38.0),
				FVector(4.0, 4.0, RingHalfSize * 2.0), FRotator(0.0, Side * 90.0, 90.0));
		}

		PlaceholderArt::AddMesh(RootComponent, Cube, Metal, Place(ArenaHalfSize + 12.0, 0.0, 48.0), FVector(16.0, ArenaHalfSize * 2.0 + 40.0, 96.0), Turn);
		PlaceholderArt::AddMesh(RootComponent, Cube, AccentLedMaterial, Place(ArenaHalfSize + 3.0, 0.0, 84.0), FVector(3.0, ArenaHalfSize * 2.0, 7.0), Turn);
	}

	// Entrance screen opposite the main camera.
	PlaceholderArt::AddMesh(RootComponent, Cube, PrimaryLedMaterial, FVector(2050.0, 0.0, 780.0), FVector(20.0, 1100.0, 420.0));
	for (const double Side : { -1.0, 1.0 })
	{
		PlaceholderArt::AddMesh(RootComponent, Cube, AccentLedMaterial, FVector(2030.0, Side * 660.0, 780.0), FVector(20.0, 90.0, 520.0));
	}
}

void AArenaActor::BuildStands()
{
	UMaterialInstanceDynamic* Concrete = PlaceholderArt::MakeMaterial(this, ESurface::Gloss, Charcoal);

	const auto MakeCrowd = [this](UMaterialInstanceDynamic* Material)
	{
		UInstancedStaticMeshComponent* Crowd = NewObject<UInstancedStaticMeshComponent>(this);
		Crowd->SetupAttachment(RootComponent);
		Crowd->SetStaticMesh(PlaceholderArt::GetSphere());
		Crowd->SetMaterial(0, Material);
		// The same seed for bodies and heads keeps each spectator's head on their shoulders as they jump.
		Crowd->InstancingRandomSeed = 7;
		Crowd->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Crowd->RegisterComponent();
		return Crowd;
	};
	UInstancedStaticMeshComponent* Bodies = MakeCrowd(CrowdMaterial);
	UInstancedStaticMeshComponent* Heads = MakeCrowd(CrowdHeadMaterial);

	// Side 2 faces the main camera's position and stays open for it.
	FRandomStream Random(7);
	for (const int32 Side : { 0, 1, 3 })
	{
		const FRotator Turn(0.0, Side * 90.0, 0.0);
		for (int32 Row = 0; Row < NumStandRows; ++Row)
		{
			const double Forward = StandStart + Row * RowDepth;
			const double Height = (Row + 1) * RowRise;
			const double HalfWidth = 620.0 + Row * 55.0;
			PlaceholderArt::AddMesh(RootComponent, PlaceholderArt::GetCube(), Concrete,
				Turn.RotateVector(FVector(Forward, 0.0, Height * 0.5)), FVector(RowDepth, HalfWidth * 2.0, Height), Turn);

			for (double Seat = -HalfWidth + 40.0; Seat < HalfWidth - 40.0; Seat += SeatSpacing)
			{
				if (Random.FRand() < 0.08f)
				{
					continue;
				}
				const FVector Base = Turn.RotateVector(FVector(Forward + Random.FRandRange(-10.0f, 10.0f), Seat + Random.FRandRange(-9.0f, 9.0f), Height));
				const double Tall = Random.FRandRange(0.9f, 1.12f);
				Bodies->AddInstance(FTransform(Turn, Base + FVector(0.0, 0.0, 52.0 * Tall), FVector(0.30, 0.44, 1.05 * Tall)));
				Heads->AddInstance(FTransform(Turn, Base + FVector(0.0, 0.0, 114.0 * Tall), FVector(0.20, 0.18, 0.25)));
			}
		}
	}
}

USpotLightComponent* AArenaActor::AddSpotLight(const FVector& Location, const FVector& Target, float Lumens, float ConeAngle)
{
	USpotLightComponent* Light = NewObject<USpotLightComponent>(this);
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocationAndRotation(Location, (Target - Location).Rotation());
	Light->SetIntensityUnits(ELightUnits::Lumens);
	Light->SetIntensity(Lumens);
	Light->SetAttenuationRadius(3500.0f);
	Light->SetInnerConeAngle(ConeAngle * 0.6f);
	Light->SetOuterConeAngle(ConeAngle);
	Light->RegisterComponent();
	return Light;
}

void AArenaActor::BuildLights()
{
	const FVector RingCenter(0.0, 0.0, RingHeight);

	// Two keys and a cool back light cast ray-traced shadows with soft edges.
	const auto AddKey = [this, &RingCenter](const FVector& Location, const FLinearColor& Color, float Lumens)
	{
		USpotLightComponent* Key = AddSpotLight(Location, RingCenter, Lumens, 34.0f);
		Key->SetLightColor(Color);
		Key->SetSourceRadius(22.0f);
		Key->SetCastRaytracedShadows(ECastRayTracedShadow::Enabled);
	};
	AddKey(FVector(-620.0, -520.0, 1050.0), FLinearColor(1.0f, 0.93f, 0.84f), 90000.0f);
	AddKey(FVector(-620.0, 560.0, 1050.0), FLinearColor(1.0f, 0.96f, 0.90f), 60000.0f);
	AddKey(FVector(820.0, 0.0, 980.0), FLinearColor(0.70f, 0.82f, 1.0f), 80000.0f);

	URectLightComponent* Overhead = NewObject<URectLightComponent>(this);
	Overhead->SetupAttachment(RootComponent);
	Overhead->SetRelativeLocationAndRotation(FVector(0.0, 0.0, 900.0), FRotator(-90.0, 0.0, 0.0));
	Overhead->SetIntensityUnits(ELightUnits::Lumens);
	Overhead->SetIntensity(45000.0f);
	Overhead->SetSourceWidth(560.0f);
	Overhead->SetSourceHeight(560.0f);
	Overhead->SetAttenuationRadius(1800.0f);
	Overhead->RegisterComponent();

	// Colored beams. They light the haze but cast no shadows, which keeps them cheap.
	for (int32 Index = 0; Index < 6; ++Index)
	{
		const double Angle = Index * UE_TWO_PI / 6.0;
		const FVector Location(FMath::Cos(Angle) * 1050.0, FMath::Sin(Angle) * 1050.0, 1150.0);
		USpotLightComponent* Beam = AddSpotLight(Location, RingCenter, MovingLightLumens, 11.0f);
		Beam->SetCastShadows(false);
		Beam->SetVolumetricScatteringIntensity(5.0f);
		MovingLights.Add(Beam);
	}

	UExponentialHeightFogComponent* Haze = NewObject<UExponentialHeightFogComponent>(this);
	Haze->SetupAttachment(RootComponent);
	Haze->SetFogDensity(0.012f);
	Haze->SetFogHeightFalloff(0.05f);
	Haze->SetFogInscatteringColor(FLinearColor::Black);
	Haze->SetVolumetricFog(true);
	Haze->RegisterComponent();
}

void AArenaActor::Dress(const FPromotionDefinition& Promotion)
{
	CanvasMaterial->SetVectorParameterValue(TEXT("Color"), Promotion.CanvasColor);
	CanvasMaterial->SetVectorParameterValue(TEXT("Accent"), Promotion.PrimaryColor);
	ApronMaterial->SetVectorParameterValue(TEXT("Color"), Promotion.PrimaryColor * 0.18f);
	PrimaryLedMaterial->SetVectorParameterValue(TEXT("Color"), Promotion.PrimaryColor);
	AccentLedMaterial->SetVectorParameterValue(TEXT("Color"), Promotion.AccentColor);
	for (int32 Index = 0; Index < MovingLights.Num(); ++Index)
	{
		MovingLights[Index]->SetLightColor(Index % 2 == 0 ? Promotion.PrimaryColor : Promotion.AccentColor);
	}
	Excitement = 0.0f;
}

void AArenaActor::Excite(float Strength)
{
	Excitement = FMath::Max(Excitement, Strength);
}

void AArenaActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Excitement = FMath::FInterpTo(Excitement, 0.0f, DeltaSeconds, 0.7f);
	LightTime += DeltaSeconds * (0.35f + Excitement);
	if (CrowdMaterial)
	{
		CrowdMaterial->SetScalarParameterValue(TEXT("Excitement"), Excitement);
		CrowdHeadMaterial->SetScalarParameterValue(TEXT("Excitement"), Excitement);
	}

	for (int32 Index = 0; Index < MovingLights.Num(); ++Index)
	{
		USpotLightComponent* Beam = MovingLights[Index];
		const float Phase = LightTime + Index * 1.3f;
		const FVector Target(FMath::Sin(Phase) * 420.0, FMath::Cos(Phase * 0.8f) * 420.0, RingHeight);
		Beam->SetRelativeRotation((Target - Beam->GetRelativeLocation()).Rotation());
		Beam->SetIntensity(MovingLightLumens * (1.0f + Excitement * 2.0f));
	}
}
