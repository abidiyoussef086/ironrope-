#include "Fighter/WrestlerActor.h"

#include "Arena/ArenaActor.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rendering/PlaceholderArt.h"

using namespace Ironrope;

namespace
{
	/** How quickly the drawn pose follows the target pose. Higher is snappier. */
	constexpr float PoseBlendSpeed = 20.0f;

	bool IsPastRopes(FVec2 Position)
	{
		return FMath::Abs(Position.X) > RingHalfSize || FMath::Abs(Position.Y) > RingHalfSize;
	}

	float GetFloorHeight(bool bOutside)
	{
		return bOutside ? 0.0f : AArenaActor::RingHeight;
	}

	/** Height of the ground under the fighter, following arcs over the ropes. */
	float GetHeight(const FFighter& Fighter)
	{
		const float Start = GetFloorHeight(Fighter.bOutside);
		if (Fighter.StateLength <= 0)
		{
			return Start;
		}

		const float Progress = FMath::Min(1.0f, static_cast<float>(Fighter.StateTicks) / static_cast<float>(Fighter.StateLength));
		const float Arc = FMath::Sin(Progress * UE_PI);
		if (Fighter.State == EFighterState::Climbing)
		{
			return FMath::Lerp(Start, GetFloorHeight(!Fighter.bOutside), Progress) + Arc * 60.0f;
		}
		if (Fighter.State == EFighterState::BeingThrown)
		{
			const float End = GetFloorHeight(Fighter.bOutside || IsPastRopes(Fighter.MoveTo));
			return FMath::Lerp(Start, End, Progress) + Arc * 110.0f;
		}
		return Start;
	}
}

AWrestlerActor::AWrestlerActor()
{
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

USceneComponent* AWrestlerActor::AddJoint(USceneComponent* Parent, const FVector& Location)
{
	USceneComponent* Joint = NewObject<USceneComponent>(this);
	Joint->SetupAttachment(Parent);
	Joint->SetRelativeLocation(Location);
	Joint->RegisterComponent();
	return Joint;
}

void AWrestlerActor::Build(const FWrestlerDefinition& InDefinition)
{
	Definition = InDefinition;
	UStaticMesh* Sphere = PlaceholderArt::GetSphere();
	UMaterialInstanceDynamic* Skin = PlaceholderArt::MakeMaterial(this, ESurface::Skin, Definition.SkinColor);
	UMaterialInstanceDynamic* Gear = PlaceholderArt::MakeMaterial(this, ESurface::Gloss, Definition.GearColor);
	UMaterialInstanceDynamic* Trim = PlaceholderArt::MakeMaterial(this, ESurface::Gloss, Definition.TrimColor);
	const double Bulk = Definition.Bulk;

	// Overlapping ellipsoids read as muscle groups and leave no gaps when joints bend.
	Pelvis = AddJoint(Root, FVector(0.0, 0.0, Pose.PelvisHeight));
	PlaceholderArt::AddMesh(Pelvis, Sphere, Gear, FVector::ZeroVector, FVector(27.0 * Bulk, 36.0 * Bulk, 26.0));
	PlaceholderArt::AddMesh(Pelvis, Sphere, Trim, FVector(0.0, 0.0, 9.0), FVector(28.0 * Bulk, 35.0 * Bulk, 8.0));

	Chest = AddJoint(Pelvis, FVector(0.0, 0.0, 10.0));
	PlaceholderArt::AddMesh(Chest, Sphere, Skin, FVector(0.0, 0.0, 10.0), FVector(23.0 * Bulk, 31.0 * Bulk, 34.0));
	PlaceholderArt::AddMesh(Chest, Sphere, Skin, FVector(1.0, 0.0, 30.0), FVector(28.0 * Bulk, 44.0 * Bulk, 36.0));
	PlaceholderArt::AddMesh(Chest, Sphere, Skin, FVector(0.0, 0.0, 47.0), FVector(13.0 * Bulk, 14.0 * Bulk, 18.0));
	PlaceholderArt::AddMesh(Chest, Sphere, Definition.bMasked ? Gear : Skin, FVector(2.0, 0.0, 62.0), FVector(20.0, 17.0, 25.0));
	PlaceholderArt::AddMesh(Chest, Sphere, Trim, FVector(-1.5, 0.0, 65.0), FVector(21.0, 18.5, 23.0));

	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double Sign = Side == 0 ? -1.0 : 1.0;

		Shoulders[Side] = AddJoint(Chest, FVector(0.0, Sign * 21.0 * Bulk, 38.0));
		PlaceholderArt::AddMesh(Shoulders[Side], Sphere, Skin, FVector::ZeroVector, FVector(18.0 * Bulk, 18.0 * Bulk, 18.0));
		PlaceholderArt::AddMesh(Shoulders[Side], Sphere, Skin, FVector(0.0, 0.0, -14.0), FVector(14.0 * Bulk, 13.0 * Bulk, 32.0));

		Elbows[Side] = AddJoint(Shoulders[Side], FVector(0.0, 0.0, -28.0));
		PlaceholderArt::AddMesh(Elbows[Side], Sphere, Trim, FVector::ZeroVector, FVector(11.5 * Bulk, 11.5 * Bulk, 12.0));
		PlaceholderArt::AddMesh(Elbows[Side], Sphere, Skin, FVector(0.0, 0.0, -13.0), FVector(11.0 * Bulk, 11.0 * Bulk, 29.0));
		PlaceholderArt::AddMesh(Elbows[Side], Sphere, Gear, FVector(0.0, 0.0, -28.0), FVector(11.0, 9.0, 12.0));

		Hips[Side] = AddJoint(Pelvis, FVector(0.0, Sign * 10.0 * Bulk, -4.0));
		PlaceholderArt::AddMesh(Hips[Side], Sphere, Gear, FVector(0.0, 0.0, -9.0), FVector(21.0 * Bulk, 20.0 * Bulk, 30.0));
		PlaceholderArt::AddMesh(Hips[Side], Sphere, Skin, FVector(0.0, 0.0, -24.0), FVector(17.0 * Bulk, 16.0 * Bulk, 42.0));

		Knees[Side] = AddJoint(Hips[Side], FVector(0.0, 0.0, -43.0));
		PlaceholderArt::AddMesh(Knees[Side], Sphere, Trim, FVector(1.0, 0.0, 0.0), FVector(15.0 * Bulk, 14.0 * Bulk, 16.0));
		PlaceholderArt::AddMesh(Knees[Side], Sphere, Gear, FVector(-1.0, 0.0, -20.0), FVector(14.0 * Bulk, 13.0 * Bulk, 42.0));
		PlaceholderArt::AddMesh(Knees[Side], Sphere, Gear, FVector(6.0, 0.0, -41.0), FVector(28.0, 11.0, 11.0));
	}
	ApplyPose();
}

void AWrestlerActor::Show(const FFighter& Previous, const FFighter& Current, EHold ActiveHold, float Alpha, float DeltaSeconds)
{
	AnimationTime += DeltaSeconds;

	const FVec2 Position = Previous.Position + (Current.Position - Previous.Position) * Alpha;
	const float Height = FMath::Lerp(GetHeight(Previous), GetHeight(Current), Alpha);
	const FRotator TargetRotation = FVector(Current.Facing.X, Current.Facing.Y, 0.0).Rotation();
	SetActorLocationAndRotation(
		FVector(Position.X, Position.Y, Height),
		FMath::RInterpTo(GetActorRotation(), TargetRotation, DeltaSeconds, 14.0f));

	const float MoveSpeed = (Current.Position - Previous.Position).Length() * TicksPerSecond;
	Pose.BlendToward(GetWrestlerPose(Current, ActiveHold, AnimationTime, MoveSpeed), FMath::Clamp(DeltaSeconds * PoseBlendSpeed, 0.0f, 1.0f));
	ApplyPose();
}

void AWrestlerActor::ApplyPose()
{
	Pelvis->SetRelativeLocationAndRotation(FVector(0.0, 0.0, Pose.PelvisHeight), FRotator(Pose.BodyPitch, 0.0, 0.0));
	Chest->SetRelativeRotation(FRotator(Pose.TorsoPitch, Pose.TorsoYaw, 0.0));
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// Roll swings a limb out to its own side.
		const double Outward = Side == 0 ? 1.0 : -1.0;
		Shoulders[Side]->SetRelativeRotation(FRotator(Pose.ArmPitch[Side], 0.0, Pose.ArmSpread[Side] * Outward));
		Elbows[Side]->SetRelativeRotation(FRotator(Pose.Elbow[Side], 0.0, 0.0));
		Hips[Side]->SetRelativeRotation(FRotator(Pose.LegPitch[Side], 0.0, Pose.LegSpread[Side] * Outward));
		Knees[Side]->SetRelativeRotation(FRotator(Pose.Knee[Side], 0.0, 0.0));
	}
}
