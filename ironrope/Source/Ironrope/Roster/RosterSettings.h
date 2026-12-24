#pragma once

#include "Engine/DeveloperSettings.h"
#include "WrestlingMatch.h"

#include "RosterSettings.generated.h"

/** One wrestler: who they are, how they look and how they play. */
USTRUCT()
struct FWrestlerDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Identity")
	FString Name = TEXT("NEW WRESTLER");

	UPROPERTY(EditAnywhere, Category = "Identity")
	FString Style;

	UPROPERTY(EditAnywhere, Category = "Look")
	FLinearColor SkinColor = FLinearColor(0.5f, 0.3f, 0.2f);

	UPROPERTY(EditAnywhere, Category = "Look")
	FLinearColor GearColor = FLinearColor(0.1f, 0.1f, 0.1f);

	UPROPERTY(EditAnywhere, Category = "Look")
	FLinearColor TrimColor = FLinearColor(0.7f, 0.7f, 0.7f);

	UPROPERTY(EditAnywhere, Category = "Look")
	bool bMasked = false;

	/** Changes width, not height or reach, so it never affects a match. */
	UPROPERTY(EditAnywhere, Category = "Look", meta = (ClampMin = 0.8, ClampMax = 1.3))
	float Bulk = 1.0f;

	/** Walking and running speed. 1 is average for all three stats. */
	UPROPERTY(EditAnywhere, Category = "Stats", meta = (ClampMin = 0.8, ClampMax = 1.2))
	float Speed = 1.0f;

	/** Damage of strikes, throws and holds. */
	UPROPERTY(EditAnywhere, Category = "Stats", meta = (ClampMin = 0.8, ClampMax = 1.2))
	float Power = 1.0f;

	/** How fast stamina comes back. */
	UPROPERTY(EditAnywhere, Category = "Stats", meta = (ClampMin = 0.8, ClampMax = 1.2))
	float Endurance = 1.0f;

	Ironrope::FFighterStats MakeStats() const { return { Speed, Power, Endurance }; }
};

/** Edit in Project Settings > Game > Roster. Stored as text in Config/DefaultGame.ini. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Roster"))
class URosterSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Roster", meta = (TitleProperty = "Name"))
	TArray<FWrestlerDefinition> Wrestlers;
};
