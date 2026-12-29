#include "SumoControls.h"

#include "InputCoreTypes.h"

namespace
{
constexpr double StickDeadZone = 0.2;
constexpr double StickStep = 0.6;

struct FKeyMap
{
	TArray<FKey> Left;
	TArray<FKey> Right;
	TArray<FKey> Up;
	TArray<FKey> Down;
	TArray<FKey> Belly;
	TArray<FKey> Guard;
};

const FKeyMap& MapOf(int32 Device)
{
	static const FKeyMap LeftHalf = {{EKeys::A}, {EKeys::D}, {EKeys::W}, {EKeys::S}, {EKeys::SpaceBar},
		{EKeys::E, EKeys::LeftShift}};
	static const FKeyMap RightHalf = {{EKeys::Left}, {EKeys::Right}, {EKeys::Up}, {EKeys::Down},
		{EKeys::RightControl, EKeys::Enter}, {EKeys::Slash, EKeys::RightShift}};
	static const FKeyMap Controller = {{EKeys::Gamepad_DPad_Left}, {EKeys::Gamepad_DPad_Right},
		{EKeys::Gamepad_DPad_Up}, {EKeys::Gamepad_DPad_Down},
		{EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Left},
		{EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_LeftShoulder,
			EKeys::Gamepad_RightShoulder, EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_RightTrigger}};
	return Device == FSumoControls::LeftKeys ? LeftHalf : (Device == FSumoControls::RightKeys ? RightHalf : Controller);
}

bool HoldsAny(const TSet<FKey>& Held, const TArray<FKey>& Keys)
{
	return Keys.ContainsByPredicate([&Held](const FKey& Key) { return Held.Contains(Key); });
}

int8 ToStickValue(double Value)
{
	// Rounds the size, so left and right come out equal.
	const int32 Size = FMath::RoundToInt32(FMath::Min(FMath::Abs(Value), 1.0) * 127.0);
	return static_cast<int8>(Value < 0.0 ? -Size : Size);
}
}

sumo::SimInput FSumoControls::FromStick(double Right, double Up, bool bBelly, bool bGuard)
{
	sumo::SimInput Input;
	Input.move_x = ToStickValue(Right);
	// The camera looks down the y axis, so up on the screen is toward smaller y.
	Input.move_y = ToStickValue(-Up);
	Input.buttons = static_cast<uint8>((bBelly ? sumo::SimInput::kBelly : 0) | (bGuard ? sumo::SimInput::kGuard : 0));
	return Input;
}

sumo::SimInput FSumoControls::Read(int32 Device) const
{
	const FDevice* State = Devices.Find(Device);
	if (!State)
	{
		return {};
	}
	const FKeyMap& Map = MapOf(Device);
	const auto Axis = [State](const TArray<FKey>& More, const TArray<FKey>& Less)
	{
		return (HoldsAny(State->Held, More) ? 1.0 : 0.0) - (HoldsAny(State->Held, Less) ? 1.0 : 0.0);
	};
	const FVector2D Stick = State->Stick.Size() > StickDeadZone ? State->Stick : FVector2D::ZeroVector;
	return FromStick(Axis(Map.Right, Map.Left) + Stick.X, Axis(Map.Up, Map.Down) + Stick.Y,
		HoldsAny(State->Held, Map.Belly), HoldsAny(State->Held, Map.Guard));
}

sumo::SimInput FSumoControls::ReadAny() const
{
	for (const TPair<int32, FDevice>& Device : Devices)
	{
		const sumo::SimInput Input = Read(Device.Key);
		if (Input != sumo::SimInput())
		{
			return Input;
		}
	}
	return {};
}

TArray<int32> FSumoControls::TakeBellyPresses()
{
	return MoveTemp(BellyPresses);
}

TArray<int32> FSumoControls::TakeMenuPresses()
{
	return MoveTemp(MenuPresses);
}

int32 FSumoControls::TakeMenuSteps()
{
	const int32 Steps = MenuSteps;
	MenuSteps = 0;
	return Steps;
}

void FSumoControls::LetGoOfButtons()
{
	for (TPair<int32, FDevice>& Device : Devices)
	{
		Device.Value.Held.Reset();
	}
}

bool FSumoControls::TakePanelPress()
{
	const bool bPressed = bPanelPressed;
	bPanelPressed = false;
	return bPressed;
}

bool FSumoControls::TakePresetPress()
{
	const bool bPressed = bPresetPressed;
	bPresetPressed = false;
	return bPressed;
}

void FSumoControls::Forget(int32 Device)
{
	Devices.Remove(Device);
	BellyPresses.Remove(Device);
	MenuPresses.Remove(Device);
}

void FSumoControls::Release()
{
	Devices.Reset();
	BellyPresses.Reset();
	MenuPresses.Reset();
	MenuSteps = 0;
}

int32 FSumoControls::DeviceOf(const FInputEvent& Event, const FKey& Key)
{
	if (Key.IsGamepadKey())
	{
		return FirstController + FMath::Max(Event.GetInputDeviceId().GetId(), 0);
	}
	if (Key == EKeys::BackSpace)
	{
		return RightKeys;
	}
	const FKeyMap& Map = MapOf(RightKeys);
	const bool bRight = Map.Left.Contains(Key) || Map.Right.Contains(Key) || Map.Up.Contains(Key) ||
		Map.Down.Contains(Key) || Map.Belly.Contains(Key) || Map.Guard.Contains(Key);
	return bRight ? RightKeys : LeftKeys;
}

bool FSumoControls::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
#if !UE_BUILD_SHIPPING
	const bool bPanel = Key == EKeys::F1 || Key == EKeys::Tab;
	const bool bPreset = Key == EKeys::F2 || Key == EKeys::Gamepad_Special_Left;
	if (bPanel || bPreset)
	{
		bPanelPressed = bPanelPressed || (bPanel && !Event.IsRepeat());
		bPresetPressed = bPresetPressed || (bPreset && !Event.IsRepeat());
		// Unreal has uses of its own for these, so it doesn't get to see them.
		return true;
	}
#endif
	if (Event.IsRepeat())
	{
		// Only a real press counts, also after LetGoOfButtons.
		return false;
	}
	const int32 Device = DeviceOf(Event, Key);
	bool bWasDown = false;
	Devices.FindOrAdd(Device).Held.Add(Key, &bWasDown);
	if (bWasDown)
	{
		return false;
	}
	const FKeyMap& Map = MapOf(Device);
	if (Map.Belly.Contains(Key))
	{
		BellyPresses.AddUnique(Device);
	}
	MenuSteps += (Map.Down.Contains(Key) ? 1 : 0) - (Map.Up.Contains(Key) ? 1 : 0);
	if (Key == EKeys::Gamepad_Special_Right || Key == EKeys::Escape || Key == EKeys::BackSpace)
	{
		MenuPresses.AddUnique(Device);
	}
	// Everyone else may use the key too.
	return false;
}

bool FSumoControls::HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	Devices.FindOrAdd(DeviceOf(Event, Key)).Held.Remove(Key);
	return false;
}

bool FSumoControls::HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Key == EKeys::Gamepad_LeftX)
	{
		Devices.FindOrAdd(DeviceOf(Event, Key)).Stick.X = Event.GetAnalogValue();
	}
	else if (Key == EKeys::Gamepad_LeftY)
	{
		FDevice& Device = Devices.FindOrAdd(DeviceOf(Event, Key));
		Device.Stick.Y = Event.GetAnalogValue();
		const double Far = FMath::Abs(Device.Stick.Y);
		if (Far > StickStep && !Device.bStepped)
		{
			Device.bStepped = true;
			MenuSteps += Device.Stick.Y < 0.0 ? 1 : -1;
		}
		else if (Far < 0.5 * StickStep)
		{
			Device.bStepped = false;
		}
	}
	return false;
}
