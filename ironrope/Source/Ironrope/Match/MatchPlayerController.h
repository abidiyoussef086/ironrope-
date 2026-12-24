#pragma once

#include "GameFramework/PlayerController.h"
#include "WrestlingMatch.h"

#include "MatchPlayerController.generated.h"

struct FInputActionValue;
class UInputAction;
class UInputMappingContext;

/** Turns keyboard and gamepad input into the plain input the match simulation reads. */
UCLASS(NotBlueprintable)
class AMatchPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AMatchPlayerController();

	/** Returns the controls for the next tick. Each button press is reported to exactly one tick. */
	Ironrope::FFighterInput ConsumeTickInput();

protected:
	virtual void SetupInputComponent() override;

private:
	UInputAction* MakeAction(const TCHAR* ActionName, bool bIsStick = false);
	void OnMove(const FInputActionValue& Value);

	UPROPERTY()
	TObjectPtr<UInputMappingContext> Mapping;

	Ironrope::FFighterInput Pending;
};
