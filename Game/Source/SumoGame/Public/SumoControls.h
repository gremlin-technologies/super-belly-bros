#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"

#include "sumo/Sim.h"

// Listens to every controller and both halves of the keyboard, each as a device of its own.
// It sees them before the rest of Unreal does, which would give all of them to one player.
//   left half:   W A S D, belly on Space, block on E or Left Shift
//   right half:  the arrow keys, belly on Right Ctrl or Enter, block on / or Right Shift
//   controller:  left stick or D-pad, belly on the bottom or left face button, block on the
//                right or top one, a shoulder button or a trigger
// Menu on a controller, Esc and Backspace are the menu button: Esc for the left half and
// Backspace for the right.
// F1 or Tab opens the tuning panel. F2, or View on a controller, switches to the next preset.
class SUMOGAME_API FSumoControls : public IInputProcessor
{
public:
	static constexpr int32 LeftKeys = 0;
	static constexpr int32 RightKeys = 1;
	static constexpr int32 FirstController = 2;

	// Right and Up go from -1 to 1, as seen on the screen.
	static sumo::SimInput FromStick(double Right, double Up, bool bBelly, bool bGuard = false);

	// What a device is pressing now. Nothing for one that was never touched.
	sumo::SimInput Read(int32 Device) const;
	// The first device that is pressing something, for play with one person here.
	sumo::SimInput ReadAny() const;
	// The devices whose belly button went down since the last call.
	TArray<int32> TakeBellyPresses();
	// The same for the menu button.
	TArray<int32> TakeMenuPresses();
	// Steps down a menu since the last call, from any device. Up is less than 0.
	int32 TakeMenuSteps();
	// Steps on one device since the last call: right or left, and down or up.
	struct FSteps
	{
		int32 Device = 0;
		int32 Right = 0;
		int32 Down = 0;
	};
	TArray<FSteps> TakeSteps();
	// The devices whose block button went down.
	TArray<int32> TakeGuardPresses();
	// Lets go of every button until it is pressed again, so that the press that closes a menu
	// doesn't go on into the match.
	void LetGoOfButtons();
	// True once for each press.
	bool TakePanelPress();
	bool TakePresetPress();
	// Lets go of everything on one device, for when it is unplugged.
	void Forget(int32 Device);
	// Lets go of everything, for when the window stops hearing about keys.
	void Release();

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& Event) override;
	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& Event) override;
	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& Event) override;

private:
	struct FDevice
	{
		TSet<FKey> Held;
		FVector2D Stick = FVector2D::ZeroVector;
		// The stick counts as a step once, until it comes back to the middle.
		bool bSteppedX = false;
		bool bSteppedY = false;
	};

	void Step(int32 Device, int32 Right, int32 Down);
	static int32 DeviceOf(const FInputEvent& Event, const FKey& Key);

	TMap<int32, FDevice> Devices;
	TArray<int32> BellyPresses;
	TArray<int32> MenuPresses;
	TArray<int32> GuardPresses;
	TArray<FSteps> Steps;
	int32 MenuSteps = 0;
	bool bPanelPressed = false;
	bool bPresetPressed = false;
};
