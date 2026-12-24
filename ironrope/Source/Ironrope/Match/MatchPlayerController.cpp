#include "Match/MatchPlayerController.h"

#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/World.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Match/MatchGameMode.h"

using Ironrope::FFighterInput;

AMatchPlayerController::AMatchPlayerController()
{
	// The match camera stays in charge even though the player controls no pawn.
	bAutoManageActiveCameraTarget = false;
}

UInputAction* AMatchPlayerController::MakeAction(const TCHAR* ActionName, bool bIsStick)
{
	UInputAction* Action = NewObject<UInputAction>(this, ActionName);
	Action->ValueType = bIsStick ? EInputActionValueType::Axis2D : EInputActionValueType::Boolean;
	return Action;
}

void AMatchPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// Actions are made in code so the prototype needs no input assets. Rebinding can replace this mapping later.
	Mapping = NewObject<UInputMappingContext>(this);
	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(InputComponent);

	UInputAction* Move = MakeAction(TEXT("Move"), true);
	const auto MapArrow = [this, Move](FKey Key, bool bVertical, bool bNegative)
	{
		FEnhancedActionKeyMapping& Arrow = Mapping->MapKey(Move, Key);
		if (bVertical)
		{
			Arrow.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Mapping));
		}
		if (bNegative)
		{
			Arrow.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
		}
	};
	MapArrow(EKeys::Up, true, false);
	MapArrow(EKeys::Down, true, true);
	MapArrow(EKeys::Right, false, false);
	MapArrow(EKeys::Left, false, true);
	Mapping->MapKey(Move, EKeys::Gamepad_Left2D).Modifiers.Add(NewObject<UInputModifierDeadZone>(Mapping));
	Input->BindAction(Move, ETriggerEvent::Triggered, this, &AMatchPlayerController::OnMove);
	Input->BindAction(Move, ETriggerEvent::Completed, this, &AMatchPlayerController::OnMove);

	const auto BindPress = [this, Input](const TCHAR* ActionName, FKey Key, FKey GamepadKey, bool FFighterInput::* Pressed)
	{
		UInputAction* Action = MakeAction(ActionName);
		Mapping->MapKey(Action, Key);
		Mapping->MapKey(Action, GamepadKey);
		Input->BindActionValueLambda(Action, ETriggerEvent::Started, [this, Pressed](const FInputActionValue&) { Pending.*Pressed = true; });
		return Action;
	};
	const auto BindHold = [this, Input, &BindPress](const TCHAR* ActionName, FKey Key, FKey GamepadKey, bool FFighterInput::* Pressed, bool FFighterInput::* Held)
	{
		UInputAction* Action = BindPress(ActionName, Key, GamepadKey, Pressed);
		Input->BindActionValueLambda(Action, ETriggerEvent::Started, [this, Held](const FInputActionValue&) { Pending.*Held = true; });
		Input->BindActionValueLambda(Action, ETriggerEvent::Completed, [this, Held](const FInputActionValue&) { Pending.*Held = false; });
	};

	BindPress(TEXT("Attack"), EKeys::A, EKeys::Gamepad_FaceButton_Left, &FFighterInput::bAttack);
	BindPress(TEXT("Grapple"), EKeys::S, EKeys::Gamepad_FaceButton_Bottom, &FFighterInput::bGrapple);
	BindPress(TEXT("Taunt"), EKeys::T, EKeys::Gamepad_FaceButton_Top, &FFighterInput::bTaunt);
	BindPress(TEXT("Pin"), EKeys::X, EKeys::Gamepad_FaceButton_Right, &FFighterInput::bPin);
	BindHold(TEXT("Run"), EKeys::Z, EKeys::Gamepad_RightTrigger, &FFighterInput::bRunPressed, &FFighterInput::bRun);
	BindHold(TEXT("Breathe"), EKeys::SpaceBar, EKeys::Gamepad_LeftTrigger, &FFighterInput::bBreathePressed, &FFighterInput::bBreathe);

	const auto BindMenu = [this, Input](const TCHAR* ActionName, TConstArrayView<FKey> Keys, void (AMatchGameMode::*Command)())
	{
		UInputAction* Action = MakeAction(ActionName);
		for (const FKey& Key : Keys)
		{
			Mapping->MapKey(Action, Key);
		}
		Input->BindActionValueLambda(Action, ETriggerEvent::Started, [this, Command](const FInputActionValue&)
		{
			if (AMatchGameMode* Match = GetWorld()->GetAuthGameMode<AMatchGameMode>())
			{
				(Match->*Command)();
			}
		});
	};
	BindMenu(TEXT("Confirm"), { EKeys::Enter, EKeys::Gamepad_Special_Right }, &AMatchGameMode::Confirm);
	BindMenu(TEXT("WrestlerSelect"), { EKeys::BackSpace, EKeys::Gamepad_LeftShoulder }, &AMatchGameMode::OpenWrestlerSelect);
	BindMenu(TEXT("GoBack"), { EKeys::Escape }, &AMatchGameMode::GoBack);
	BindMenu(TEXT("Mute"), { EKeys::M }, &AMatchGameMode::ToggleMute);
	BindMenu(TEXT("NextPromotion"), { EKeys::Tab, EKeys::Gamepad_Special_Left }, &AMatchGameMode::NextPromotion);
	BindMenu(TEXT("GraphicsQuality"), { EKeys::G }, &AMatchGameMode::CycleGraphicsQuality);

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(Mapping, 0);
	}
}

void AMatchPlayerController::OnMove(const FInputActionValue& Value)
{
	// The camera looks along world X, so screen up is +X and screen right is +Y.
	const FVector2D Stick = Value.Get<FVector2D>();
	Pending.Move = { static_cast<float>(Stick.Y), static_cast<float>(Stick.X) };
}

FFighterInput AMatchPlayerController::ConsumeTickInput()
{
	const FFighterInput Result = Pending;
	Pending = FFighterInput();
	Pending.Move = Result.Move;
	Pending.bRun = Result.bRun;
	Pending.bBreathe = Result.bBreathe;
	return Result;
}
