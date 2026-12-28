#include "SumoControls.h"

#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
constexpr double StickDeadZone = 0.2;

double FromKeys(const APlayerController& Player, const FKey& Less, const FKey& More)
{
	return (Player.IsInputKeyDown(More) ? 1.0 : 0.0) - (Player.IsInputKeyDown(Less) ? 1.0 : 0.0);
}

int8 ToStickValue(double Value)
{
	// Rounds the size, so left and right come out equal.
	const int32 Size = FMath::RoundToInt32(FMath::Min(FMath::Abs(Value), 1.0) * 127.0);
	return static_cast<int8>(Value < 0.0 ? -Size : Size);
}
}

sumo::SimInput SumoControls::FromStick(double Right, double Up, bool bBelly)
{
	sumo::SimInput Input;
	Input.move_x = ToStickValue(Right);
	// The camera looks down the y axis, so up on the screen is toward smaller y.
	Input.move_y = ToStickValue(-Up);
	Input.buttons = bBelly ? sumo::SimInput::kBelly : uint8{0};
	return Input;
}

sumo::SimInputs SumoControls::Read(const APlayerController& Player)
{
	double LeftRight = FromKeys(Player, EKeys::A, EKeys::D);
	double LeftUp = FromKeys(Player, EKeys::S, EKeys::W);

	const FVector2D Stick(Player.GetInputAnalogKeyState(EKeys::Gamepad_LeftX),
		Player.GetInputAnalogKeyState(EKeys::Gamepad_LeftY));
	if (Stick.Size() > StickDeadZone)
	{
		LeftRight += Stick.X;
		LeftUp += Stick.Y;
	}

	return {
		FromStick(LeftRight, LeftUp,
			Player.IsInputKeyDown(EKeys::SpaceBar) || Player.IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom)),
		FromStick(FromKeys(Player, EKeys::Left, EKeys::Right), FromKeys(Player, EKeys::Down, EKeys::Up),
			Player.IsInputKeyDown(EKeys::RightControl)),
	};
}
