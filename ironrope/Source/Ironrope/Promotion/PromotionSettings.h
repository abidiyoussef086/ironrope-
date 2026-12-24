#pragma once

#include "Engine/DeveloperSettings.h"
#include "MatchRules.h"

#include "PromotionSettings.generated.h"

/** One wrestling company: its look and its house rules. */
USTRUCT()
struct FPromotionDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Identity")
	FString Name;

	UPROPERTY(EditAnywhere, Category = "Identity")
	FString Venue;

	UPROPERTY(EditAnywhere, Category = "Identity")
	FString Tagline;

	UPROPERTY(EditAnywhere, Category = "Look")
	FLinearColor PrimaryColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, Category = "Look")
	FLinearColor AccentColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, Category = "Look")
	FLinearColor CanvasColor = FLinearColor(0.6f, 0.6f, 0.6f);

	/** Off means wrestlers can stay outside forever. */
	UPROPERTY(EditAnywhere, Category = "Rules")
	bool bRingOutEnabled = true;

	/** One count per second. */
	UPROPERTY(EditAnywhere, Category = "Rules", meta = (ClampMin = 1))
	int32 RingOutCount = 10;

	UPROPERTY(EditAnywhere, Category = "Rules")
	bool bFallsCountAnywhere = false;

	/** 0 means no time limit. */
	UPROPERTY(EditAnywhere, Category = "Rules", meta = (ClampMin = 0))
	int32 TimeLimitMinutes = 10;

	Ironrope::FMatchRules MakeRules() const;
};

/** Edit in Project Settings > Game > Promotions. Stored as text in Config/DefaultGame.ini. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Promotions"))
class UPromotionSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Promotions", meta = (TitleProperty = "Name"))
	TArray<FPromotionDefinition> Promotions;
};
