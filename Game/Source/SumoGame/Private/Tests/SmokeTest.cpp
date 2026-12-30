#include "CoreMinimal.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SSumoScreens.h"
#include "SumoControls.h"
#include "SumoLaunchOptions.h"
#include "SumoScreen.h"
#include "SumoShow.h"
#include "SumoSynth.h"
#include "SumoTuning.h"
#include "SumoUnits.h"
#include "SumoWardrobe.h"
#include "UdpTransport.h"

#include "sumo/KnownHashes.h"
#include "sumo/LocalMatch.h"
#include "sumo/LockstepMatch.h"
#include "sumo/Sim.h"

#if WITH_DEV_AUTOMATION_TESTS

// The core built inside Unreal must give the same results as the plain build, whose
// tests check the same numbers.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoSmokeTest, "Sumo.Smoke",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoSmokeTest::RunTest(const FString& Parameters)
{
	sumo::SimState State = sumo::StartState();
	const uint64 StartHash = sumo::HashState(State);
	TestTrue(FString::Printf(TEXT("Start state hash is %llu"), StartHash), StartHash == sumo::kStartHash);

	for (int32 Tick = 0; Tick < 100; ++Tick)
	{
		State = sumo::Step(State, {}, {});
	}
	const uint64 LaterHash = sumo::HashState(State);
	TestTrue(FString::Printf(TEXT("Hash after 100 idle ticks is %llu"), LaterHash),
		LaterHash == sumo::kHundredIdleTicksHash);
	return true;
}

// Frames of any length give the same match, also with Unreal's compiler settings.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoFrameRateTest, "Sumo.FrameRate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoFrameRateTest::RunTest(const FString& Parameters)
{
	constexpr int64 Second = 1000000000;
	for (const int64 Rate : {30, 60, 144})
	{
		sumo::LocalMatch Match;
		for (int64 Frame = 0; Frame < 10 * Rate; ++Frame)
		{
			Match.Advance((Frame + 1) * Second / Rate - Frame * Second / Rate, sumo::ScriptedInputs);
		}
		TestEqual(FString::Printf(TEXT("Ticks at %lld frames a second"), Rate), static_cast<int32>(Match.Current().tick), 600);
		TestTrue(FString::Printf(TEXT("Hash at %lld frames a second"), Rate),
			sumo::HashState(Match.Current()) == sumo::kScriptedMatchHash);
	}

	sumo::SimState Four = sumo::StartState(4);
	while (Four.tick < 600)
	{
		Four = sumo::Step(Four, sumo::ScriptedInputs(Four.tick), {});
	}
	TestTrue(TEXT("Hash of a match of four"), sumo::HashState(Four) == sumo::kScriptedMatchOfFourHash);

	Four = sumo::StartState(4);
	while (Four.tick < 600)
	{
		Four = sumo::Step(Four, sumo::GuardedInputs(Four.tick), {});
	}
	TestTrue(TEXT("Hash of a match with blocks and steps"), sumo::HashState(Four) == sumo::kGuardedMatchHash);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoControlsTest, "Sumo.Controls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoControlsTest::RunTest(const FString& Parameters)
{
	const sumo::SimInput UpRight = FSumoControls::FromStick(1.0, 1.0, true);
	TestEqual(TEXT("Right is along x"), static_cast<int32>(UpRight.move_x), 127);
	TestEqual(TEXT("Up the screen is against y"), static_cast<int32>(UpRight.move_y), -127);
	TestEqual(TEXT("Belly button"), static_cast<int32>(UpRight.buttons), static_cast<int32>(sumo::SimInput::kBelly));

	const sumo::SimInput TooFar = FSumoControls::FromStick(-2.0, 0.5, false);
	TestEqual(TEXT("Stick and key together stop at full"), static_cast<int32>(TooFar.move_x), -127);
	TestEqual(TEXT("Half a stick"), static_cast<int32>(TooFar.move_y), -64);
	TestEqual(TEXT("No button"), static_cast<int32>(TooFar.buttons), 0);
	TestEqual(TEXT("Both buttons"), static_cast<int32>(FSumoControls::FromStick(0.0, 0.0, true, true).buttons),
		static_cast<int32>(sumo::SimInput::kBelly | sumo::SimInput::kGuard));
	return true;
}

// Two controllers and both halves of the keyboard at once, each on its own.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoDevicesTest, "Sumo.Devices",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoDevicesTest::RunTest(const FString& Parameters)
{
	FSlateApplication& Slate = FSlateApplication::Get();
	FSumoControls Controls;
	const auto Device = [](int32 Id) { return FInputDeviceId::CreateFromInternalId(Id); };
	const auto KeyOn = [&Device](int32 Id, const FKey& Key)
	{
		return FKeyEvent(Key, FModifierKeysState(), Device(Id), false, 0, 0);
	};
	const auto Push = [&](int32 Id, const FKey& Key, float Value)
	{
		Controls.HandleAnalogInputEvent(Slate,
			FAnalogInputEvent(Key, FModifierKeysState(), Device(Id), false, 0, 0, Value));
	};
	constexpr int32 First = FSumoControls::FirstController;
	constexpr int32 Second = FSumoControls::FirstController + 1;

	Push(0, EKeys::Gamepad_LeftX, 1.0f);
	Push(1, EKeys::Gamepad_LeftX, -1.0f);
	Push(1, EKeys::Gamepad_LeftY, 0.1f);
	Controls.HandleKeyDownEvent(Slate, KeyOn(1, EKeys::Gamepad_FaceButton_Bottom));
	Controls.HandleKeyDownEvent(Slate, KeyOn(0, EKeys::W));
	Controls.HandleKeyDownEvent(Slate, KeyOn(0, EKeys::Down));
	Controls.HandleKeyDownEvent(Slate, KeyOn(0, EKeys::RightControl));

	TestTrue(TEXT("First controller"), Controls.Read(First) == FSumoControls::FromStick(1.0, 0.0, false));
	TestTrue(TEXT("Second controller"), Controls.Read(Second) == FSumoControls::FromStick(-1.0, 0.1, true));
	TestTrue(TEXT("Left keys"), Controls.Read(FSumoControls::LeftKeys) == FSumoControls::FromStick(0.0, 1.0, false));
	TestTrue(TEXT("Right keys"), Controls.Read(FSumoControls::RightKeys) == FSumoControls::FromStick(0.0, -1.0, true));
	TestTrue(TEXT("A device nobody touched"), Controls.Read(9) == sumo::SimInput());

	const TArray<int32> Presses = Controls.TakeBellyPresses();
	TestTrue(TEXT("Who pressed belly, in order"), Presses == TArray<int32>({Second, FSumoControls::RightKeys}));
	TestTrue(TEXT("Each press counts once"), Controls.TakeBellyPresses().IsEmpty());

	Controls.HandleKeyUpEvent(Slate, KeyOn(1, EKeys::Gamepad_FaceButton_Bottom));
	Push(1, EKeys::Gamepad_LeftX, 0.1f);
	TestTrue(TEXT("Let go, and a stick near the middle is at rest"), Controls.Read(Second) == sumo::SimInput());

	// The other button, on every device. It is no belly press.
	Controls.TakeBellyPresses();
	const auto Guards = [&Controls](int32 From) { return Controls.Read(From).buttons == sumo::SimInput::kGuard; };
	for (const FKey& Key : {EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_LeftShoulder,
			EKeys::Gamepad_RightShoulder, EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_RightTrigger})
	{
		Controls.HandleKeyDownEvent(Slate, KeyOn(1, Key));
		TestTrue(FString::Printf(TEXT("%s blocks"), *Key.ToString()), Guards(Second));
		Controls.HandleKeyUpEvent(Slate, KeyOn(1, Key));
		TestTrue(TEXT("Let go again"), Controls.Read(Second) == sumo::SimInput());
	}
	Controls.HandleKeyUpEvent(Slate, KeyOn(0, EKeys::RightControl));
	for (const FKey& Key : {EKeys::Slash, EKeys::RightShift})
	{
		Controls.HandleKeyDownEvent(Slate, KeyOn(0, Key));
		TestTrue(FString::Printf(TEXT("%s blocks on the right"), *Key.ToString()), Guards(FSumoControls::RightKeys));
		Controls.HandleKeyUpEvent(Slate, KeyOn(0, Key));
	}
	for (const FKey& Key : {EKeys::E, EKeys::LeftShift})
	{
		Controls.HandleKeyDownEvent(Slate, KeyOn(0, Key));
		TestTrue(FString::Printf(TEXT("%s blocks on the left"), *Key.ToString()), Guards(FSumoControls::LeftKeys));
		Controls.HandleKeyUpEvent(Slate, KeyOn(0, Key));
	}
	TestTrue(TEXT("None of them is a belly press"), Controls.TakeBellyPresses().IsEmpty());

	// Unplugged in the middle of a press, and plugged back in.
	Controls.HandleKeyDownEvent(Slate, KeyOn(1, EKeys::Gamepad_FaceButton_Bottom));
	Push(1, EKeys::Gamepad_LeftX, 1.0f);
	Controls.Forget(Second);
	TestTrue(TEXT("Nothing stays held on it"), Controls.Read(Second) == sumo::SimInput());
	TestTrue(TEXT("Its press doesn't count any more"), Controls.TakeBellyPresses().IsEmpty());
	TestTrue(TEXT("The others are still held"), Controls.Read(First) == FSumoControls::FromStick(1.0, 0.0, false));

	// The menu: Menu on a controller, Esc and Backspace for the halves of the keyboard.
	Controls.TakeMenuSteps();
	Controls.HandleKeyDownEvent(Slate, KeyOn(1, EKeys::Gamepad_Special_Right));
	Controls.HandleKeyDownEvent(Slate, KeyOn(0, EKeys::BackSpace));
	Controls.HandleKeyDownEvent(Slate, KeyOn(0, EKeys::Escape));
	TestTrue(TEXT("Who pressed menu"), Controls.TakeMenuPresses() ==
		TArray<int32>({Second, FSumoControls::RightKeys, FSumoControls::LeftKeys}));
	Push(1, EKeys::Gamepad_LeftY, -1.0f);
	Push(1, EKeys::Gamepad_LeftY, -0.9f);
	TestEqual(TEXT("A stick held down is one step"), Controls.TakeMenuSteps(), 1);
	Push(1, EKeys::Gamepad_LeftY, 0.0f);
	Push(1, EKeys::Gamepad_LeftY, 1.0f);
	Controls.HandleKeyDownEvent(Slate, KeyOn(1, EKeys::Gamepad_DPad_Up));
	TestEqual(TEXT("Two steps up"), Controls.TakeMenuSteps(), -2);

	// The press that closes a menu doesn't go on into the match, also when the key repeats.
	Controls.HandleKeyDownEvent(Slate, KeyOn(0, EKeys::SpaceBar));
	Controls.LetGoOfButtons();
	Controls.HandleKeyDownEvent(Slate, FKeyEvent(EKeys::SpaceBar, FModifierKeysState(), Device(0), true, 0, 0));
	TestEqual(TEXT("Space no longer counts as held"),
		static_cast<int32>(Controls.Read(FSumoControls::LeftKeys).buttons), 0);

	// Steps on a menu, one for each push, and only the way the stick points most.
	Controls.Release();
	Controls.HandleKeyDownEvent(Slate, FKeyEvent(EKeys::Right, FModifierKeysState(), Device(0), false, 0, 0));
	Controls.HandleKeyDownEvent(Slate, FKeyEvent(EKeys::W, FModifierKeysState(), Device(0), false, 0, 0));
	Controls.HandleKeyDownEvent(Slate, FKeyEvent(EKeys::E, FModifierKeysState(), Device(0), false, 0, 0));
	for (const float Far : {0.4f, 0.9f, 1.0f, 0.1f, -1.0f})
	{
		Push(1, EKeys::Gamepad_LeftY, 0.5f * Far);
		Push(1, EKeys::Gamepad_LeftX, Far);
	}
	const TArray<FSumoControls::FSteps> Steps = Controls.TakeSteps();
	if (TestEqual(TEXT("Steps"), Steps.Num(), 4))
	{
		TestTrue(TEXT("Right on the right half"), Steps[0].Device == FSumoControls::RightKeys && Steps[0].Right == 1 && Steps[0].Down == 0);
		TestTrue(TEXT("Up on the left half"), Steps[1].Device == FSumoControls::LeftKeys && Steps[1].Right == 0 && Steps[1].Down == -1);
		TestTrue(TEXT("Right and then left on a controller"), Steps[2].Device >= FSumoControls::FirstController && Steps[2].Right == 1 &&
			Steps[3].Right == -1 && Steps[3].Down == 0);
	}
	TestTrue(TEXT("Taken once"), Controls.TakeSteps().IsEmpty());
	TestTrue(TEXT("The block button"), Controls.TakeGuardPresses() == TArray<int32>{FSumoControls::LeftKeys});

	Controls.Release();
	TestTrue(TEXT("Everything let go"), Controls.ReadAny() == sumo::SimInput());
	return true;
}

namespace
{
double WidthNeeded(const FSumoCameraPose& Camera, const FVector& Point, double Aspect = 16.0 / 9.0)
{
	const FVector Seen = Camera.Rotation.Quaternion().Inverse().RotateVector(Point - Camera.Location);
	return FMath::Max(FMath::Abs(Seen.Y), FMath::Abs(Seen.Z) * Aspect) / Seen.X /
		FMath::Tan(FMath::DegreesToRadians(0.5 * Camera.FieldOfView));
}
}

// What the screen says from the title to the rematch, and that all of it fits. The layout is
// 1920 wide on every screen, so what fits there fits on 1280 by 720 and on 4K.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoScreensTest, "Sumo.Screens",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoScreensTest::RunTest(const FString& Parameters)
{
	const FSumoTuning Tuning(FSumoTuning::DefaultFolder());
	const sumo::SimTuning& Rules = Tuning.GetRules();
	const TSharedRef<SSumoScreens> Widget = SNew(SSumoScreens);
	TestTrue(TEXT("Every drawing and the letters are there"), Widget->GetInk().IsComplete());
	FSumoWardrobe Wardrobe;
	const auto Look = [&](const TCHAR* What, const sumo::Session& Session, const sumo::SimState& State)
	{
		const FSumoScreen Screen = FSumoScreen::Describe(Session, State, Rules, &Wardrobe);
		Widget->Show(Screen);
		const float Widest = Widget->MeasureWidest();
		TestTrue(FString::Printf(TEXT("%s: %.0f wide fits"), What, Widest), Widest > 50.0f && Widest < 1880.0f);
		return Screen;
	};

	sumo::Session Session;
	sumo::SimState State = sumo::StartState();
	FSumoScreen Screen = Look(TEXT("Title"), Session, State);
	TestFalse(TEXT("There's a title"), Screen.Title.IsEmpty());
	TestTrue(TEXT("It says how to join"), Screen.Hint.Contains(TEXT("Space")) && Screen.Hint.Contains(TEXT("Right Ctrl")));

	Session.PressBelly(FSumoControls::LeftKeys, State);
	Wardrobe.Enter(FSumoControls::LeftKeys, 0);
	Screen = Look(TEXT("One dresses"), Session, State);
	TestTrue(TEXT("P1 has a list, with the arena at the end"), Screen.Columns[0].bShow &&
		Screen.Columns[0].Lines.Num() == FSumoLook::PickCount + 1 && Screen.Columns[0].Lines.Last().Title == TEXT("Arena"));
	TestTrue(TEXT("Its first line is chosen"), Screen.Columns[0].Lines[0].bChosen && !Screen.Columns[0].Lines[1].bChosen);
	TestTrue(TEXT("The next one can join"), Screen.Columns[1].Below.Contains(TEXT("Right Ctrl")) &&
		!Screen.Columns[1].Below.Contains(TEXT("Space")) && !Screen.Columns[2].bShow);
	TestTrue(TEXT("Nothing in the corners"), !Screen.Chips[0].bShow && Screen.Hint.IsEmpty());

	Session.PressBelly(FSumoControls::LeftKeys, State);
	Screen = Look(TEXT("One here"), Session, State);
	TestTrue(TEXT("P1 has Space"), Screen.Chips[0].bShow && Screen.Chips[0].Below == TEXT("Belly: Space\nBlock: E"));
	TestFalse(TEXT("Nobody else yet"), Screen.Chips[1].bShow);
	TestFalse(TEXT("Space is taken"), Screen.Hint.Contains(TEXT("Join: Space")));

	int32 Seat = 0;
	for (const int32 Device : {FSumoControls::RightKeys, FSumoControls::FirstController, FSumoControls::FirstController + 1})
	{
		Session.PressBelly(Device, State);
		Wardrobe.Enter(Device, ++Seat);
		Look(TEXT("More here"), Session, State);
	}
	// The widest and the highest the lists can get still leaves the wrestlers over them free.
	FVector2f Most(0.0f, 0.0f);
	for (int32 Pick = 0; Pick < FSumoLook::PickCount; ++Pick)
	{
		for (int32 Choice = 0; Choice < FSumoLook::CountOf(static_cast<ESumoPick>(Pick)); ++Choice)
		{
			Screen = Look(TEXT("Dressing"), Session, State);
			Most = FVector2f::Max(Most, Widget->MeasureColumns());
			Wardrobe.Move(FSumoControls::RightKeys, 1, 0);
			Wardrobe.Move(FSumoControls::FirstController, 1, 0);
		}
		Wardrobe.Move(FSumoControls::RightKeys, 0, 1);
		Wardrobe.Move(FSumoControls::FirstController, 0, 1);
	}
	for (int32 Place = 0; Place < static_cast<int32>(ESumoPlace::Count); ++Place)
	{
		Screen = Look(TEXT("Picking the arena"), Session, State);
		Most = FVector2f::Max(Most, Widget->MeasureColumns());
		TestTrue(TEXT("Everyone sees the same one"), Screen.Columns[1].Lines.Last().bChosen && !Screen.Columns[3].Lines.Last().bChosen &&
			Screen.Columns[1].Lines.Last().Choice == Screen.Columns[3].Lines.Last().Choice);
		Wardrobe.Move(FSumoControls::RightKeys, 1, 0);
	}
	TestTrue(FString::Printf(TEXT("The lists are %.0f by %.0f"), Most.X, Most.Y), Most.X < 409.0f && Most.Y < 405.0f);
	TestTrue(TEXT("P1 is ready and P2 isn't"), Screen.Columns[0].Name.Contains(TEXT("Ready!")) && Screen.Columns[0].Lines.IsEmpty() &&
		!Screen.Columns[1].Lines.IsEmpty());
	for (const int32 Device : {FSumoControls::RightKeys, FSumoControls::FirstController, FSumoControls::FirstController + 1})
	{
		Session.PressBelly(Device, State);
	}
	Screen = Look(TEXT("All ready"), Session, State);
	TestTrue(TEXT("Nobody else can join"), Screen.Hint.IsEmpty() && Screen.Heading.IsEmpty());

	Session.SkipJoining();
	State = sumo::StartMatch(4, Rules);
	Screen = Look(TEXT("First countdown"), Session, State);
	TestTrue(TEXT("It teaches the button"), Screen.BelowBanner.Contains(TEXT("hold to charge")) && Screen.BelowBanner.Contains(TEXT("dodge")));
	TestEqual(TEXT("P4 has a controller"), Screen.Chips[3].Below, FString(TEXT("Belly: Bottom button\nBlock: Right button")));

	State.countdown = 0;
	State.clock = 60;
	State.wrestlers[1].perfects = 1;
	Screen = Look(TEXT("A perfect one right away"), Session, State);
	TestTrue(TEXT("Its burst takes the place of the buttons"), Screen.Chips[1].Below.IsEmpty() && Screen.Chips[1].Bursts.Earned() == 1);
	TestTrue(TEXT("The others still see theirs"), !Screen.Chips[0].Below.IsEmpty() && Screen.Chips[0].Bursts.Full.IsEmpty());
	State.wrestlers[1].perfects = 0;
	State.clock = 600;
	Screen = Look(TEXT("In a round"), Session, State);
	TestTrue(TEXT("Only the clock and the score"), Screen.Banner.IsEmpty() && Screen.BelowBanner.IsEmpty() && Screen.Clock == TEXT("21") && !Screen.bClockHot);

	// Little bursts say how far everyone is from a mega belly, and how much of it is left. No words.
	State.wrestlers[1].perfects = 2;
	State.wrestlers[1].wins = 1;
	State.wrestlers[2].mega = 330;
	Screen = Look(TEXT("Mega belly"), Session, State);
	const auto Bursts = [](const FSumoScreen::FBursts& Shown)
	{
		return TArray<float>(Shown.Full);
	};
	TestTrue(TEXT("None yet"), Bursts(Screen.Chips[0].Bursts) == TArray<float>({0.0f, 0.0f, 0.0f}));
	TestTrue(TEXT("Two of three"), Bursts(Screen.Chips[1].Bursts) == TArray<float>({1.0f, 1.0f, 0.0f}) && !Screen.Chips[1].Bursts.bMega);
	TestTrue(TEXT("The last one runs out first"), Screen.Chips[2].Bursts.bMega && Screen.Chips[2].Bursts.Full[1] == 1.0f &&
		FMath::IsNearlyEqual(Screen.Chips[2].Bursts.Full[2], 0.75f, 0.01f));
	TestTrue(TEXT("Nothing in words"), Screen.Chips[1].Below.IsEmpty() && Screen.Chips[2].Below.IsEmpty());
	TestTrue(TEXT("Everyone can read who"), Screen.Banner.Contains(TEXT("P3")));
	TestTrue(TEXT("One round won, of three"), Screen.Chips[1].Wins == 1 && Screen.Chips[1].Goal == 3 && Screen.Chips[0].Wins == 0);
	{
		sumo::SimTuning Many = Rules;
		Many.perfects_needed = sumo::Fixed::FromInt(12);
		Many.wins_needed = sumo::Fixed::FromInt(9);
		const FSumoScreen Long = FSumoScreen::Describe(Session, State, Many, &Wardrobe);
		TestTrue(TEXT("Too many for a row"), Long.Chips[1].Bursts.Full.Num() == 1 && Long.Chips[1].Bursts.Count == TEXT("2/12") &&
			Long.Chips[1].Goal == 0 && Long.Chips[1].Score == TEXT("1/9"));
		Many.perfects_needed = sumo::Fixed();
		State.wrestlers[1].mega = 0;
		TestTrue(TEXT("Turned off"), FSumoScreen::Describe(Session, State, Many, &Wardrobe).Chips[1].Bursts.Full.IsEmpty());
	}

	// Over each head, wherever the camera is.
	{
		const FSumoCameraPose Camera = FSumoShow::RestingCamera();
		FVector2f Spot;
		TestTrue(TEXT("What the camera looks at is in the middle"),
			FSumoScreen::Project(Camera.Location + 900.0 * Camera.Rotation.Vector(), Camera, 16.0 / 9.0, Spot) &&
			FVector2f::Distance(Spot, FVector2f(960.0f, 540.0f)) < 0.5f);
		TestFalse(TEXT("Behind it is nowhere"),
			FSumoScreen::Project(Camera.Location - 900.0 * Camera.Rotation.Vector(), Camera, 16.0 / 9.0, Spot));
		const FVector Edge = Camera.Location + 1000.0 * (Camera.Rotation.Vector() +
			FMath::Tan(FMath::DegreesToRadians(0.5 * Camera.FieldOfView)) * FRotationMatrix(Camera.Rotation).GetUnitAxis(EAxis::Y));
		for (const double Aspect : {4.0 / 3.0, 16.0 / 9.0, 21.0 / 9.0})
		{
			FSumoScreen::Project(Edge, Camera, Aspect, Spot);
			TestTrue(TEXT("The right edge of the picture"), FMath::IsNearlyEqual(static_cast<double>(Spot.X), 960.0 + 0.5 * FMath::Max(1920.0, 1080.0 * Aspect), 1.0));
		}

		State.wrestlers[0].counter = 10;
		State.wrestlers[0].perfects = 1;
		Screen.AddTag(0, State, Rules, FVector::ZeroVector, false, Camera, 16.0 / 9.0);
		Screen.AddTag(1, State, Rules, FVector::ZeroVector, false, Camera, 16.0 / 9.0);
		State.wrestlers[1].grown = 15;
		const FVector2f Usual = Screen.Tags[1].Spot;
		TestTrue(TEXT("A name"), Screen.Tags[1].bShow && Screen.Tags[1].Name == TEXT("P2") && Screen.Tags[1].Bursts.Full.IsEmpty());
		TestTrue(TEXT("A perfect block shows"), Bursts(Screen.Tags[0].Bursts) == TArray<float>({1.0f, 0.0f, 0.0f}));
		Screen.AddTag(1, State, Rules, FVector::ZeroVector, false, Camera, 16.0 / 9.0);
		TestTrue(TEXT("Higher over someone bigger"), Screen.Tags[1].Spot.Y < Usual.Y - 20.0f);
		Screen.AddTag(1, State, Rules, FVector(0.0, 0.0, -80.0), true, Camera, 16.0 / 9.0);
		TestFalse(TEXT("Not over someone who fell out"), Screen.Tags[1].bShow);
	}

	// Whoever is out stands at the top in the middle, so the scores and the clock keep to the sides.
	for (const uint32 Players : {3u, 4u})
	{
		State = sumo::StartMatch(Players, Rules);
		State.countdown = 0;
		State.clock = 600;
		for (sumo::Wrestler& Wrestler : State.wrestlers)
		{
			// Nothing stands wider under the scores.
			Wrestler.mega = 360;
		}
		Screen = Look(TEXT("With a bench"), Session, State);
		TestTrue(TEXT("Half on each side"), Screen.IsOnTheLeft(1) && !Screen.IsOnTheLeft(2));
		const float Corner = Widget->MeasureCorner();
		FSumoShow Show;
		Show.SetTuning(Tuning.GetShow(), Rules);
		TArray<FVector> Shown;
		for (uint32 Player = 0; Player < Players; ++Player)
		{
			Shown.Add(SumoUnits::ToWorld(State.wrestlers[Player].position));
		}
		State.wrestlers[0].out = 1;
		State.wrestlers[Players - 1].out = 1;
		for (int32 Frame = 0; Frame < 240; ++Frame)
		{
			Show.Update(1.0 / 60.0, State, Shown);
		}
		for (const double Aspect : {4.0 / 3.0, 16.0 / 9.0, 21.0 / 9.0})
		{
			// The screens are 1920 by 1080 in the middle of the picture, as big as fits.
			const double HalfPicture = 0.5 * FMath::Max(1920.0, 1080.0 * Aspect);
			double Reach = 0.0;
			for (const uint32 Player : {0u, Players - 1})
			{
				for (const double Aside : {-80.0, 80.0})
				{
					const FVector Head = Show.GetPose(Player).Location + FVector(Aside, 0.0, 250.0);
					Reach = FMath::Max(Reach, HalfPicture * WidthNeeded(Show.GetCamera(Aspect), Head, 0.0));
				}
			}
			TestTrue(FString::Printf(TEXT("%u players at %.2f: the bench reaches %.0f from the middle, the scores %.0f from the side"),
				Players, Aspect, Reach, Corner), Reach + Corner < 940.0);
		}
	}

	Session.PressMenu(FSumoControls::RightKeys);
	Session.Move(1);
	Screen = Look(TEXT("Paused"), Session, State);
	TestTrue(TEXT("The second choice"), Screen.Choices.Num() == 5 && Screen.Chosen == 1);
	Session.PressMenu(FSumoControls::RightKeys);

	State.won_by = 3;
	State.ready = 1;
	Screen = Look(TEXT("Match over"), Session, State);
	TestTrue(TEXT("Who won"), Screen.Banner.Contains(TEXT("P3")));
	TestTrue(TEXT("Who is ready"), Screen.Chips[0].Below == TEXT("Ready!") && Screen.Chips[1].Below == TEXT("Right Ctrl"));

	Session.Unplug(FSumoControls::FirstController + 1);
	Screen = Look(TEXT("Unplugged"), Session, State);
	TestTrue(TEXT("Whose controller"), Screen.Banner.Contains(TEXT("P4")));
	Session.PressMenu(FSumoControls::LeftKeys);
	Screen = Look(TEXT("Paused without P4"), Session, State);
	TestEqual(TEXT("One choice more"), Screen.Choices.Num(), 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoLaunchOptionsTest, "Sumo.LaunchOptions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoLaunchOptionsTest::RunTest(const FString& Parameters)
{
	using ELink = FSumoLaunchOptions::ELink;
	const FSumoLaunchOptions None = FSumoLaunchOptions::Parse(TEXT("Sumo -nullrhi"));
	TestTrue(TEXT("No link by default"), None.Link == ELink::None && !None.bScripted && None.StopAtTick == 0);

	const FSumoLaunchOptions Host = FSumoLaunchOptions::Parse(TEXT("Sumo --host --scripted --stop-at 10000"));
	TestTrue(TEXT("Host"), Host.Link == ELink::Host && Host.bScripted);
	TestEqual(TEXT("Usual port"), Host.HostPort, FUdpTransport::DefaultPort);
	TestEqual(TEXT("Stop"), static_cast<int32>(Host.StopAtTick), 10000);
	TestEqual(TEXT("Port"), FSumoLaunchOptions::Parse(TEXT("--host 9000")).HostPort, 9000);

	const FSumoLaunchOptions Join = FSumoLaunchOptions::Parse(TEXT("--join 10.0.0.2:9000 -log"));
	TestTrue(TEXT("Join"), Join.Link == ELink::Join);
	TestEqual(TEXT("Address"), Join.JoinAddress, FString(TEXT("10.0.0.2:9000")));
	TestEqual(TEXT("Tuning"), FSumoLaunchOptions::Parse(TEXT("--tuning /tmp/feel")).TuningFolder,
		FString(TEXT("/tmp/feel")));
	TestTrue(TEXT("Four wrestlers"), FSumoLaunchOptions::Parse(TEXT("Sumo --scripted --players 4")).Players == 4 && None.Players == 2 &&
		FSumoLaunchOptions::Parse(TEXT("Sumo --players 9")).Players == 4);
	TestTrue(TEXT("An arena"), FSumoLaunchOptions::Parse(TEXT("Sumo --arena Cookie")).Arena.Get(ESumoPlace::Count) == ESumoPlace::Cookie && !None.Arena &&
		!FSumoLaunchOptions::Parse(TEXT("Sumo --arena Moon")).Arena);
	TestTrue(TEXT("Plain"), FSumoLaunchOptions::Parse(TEXT("Sumo --plain")).bPlain && !None.bPlain);
	TestEqual(TEXT("Picture"), FSumoLaunchOptions::Parse(TEXT("--picture /tmp/a.png")).PictureFile,
		FString(TEXT("/tmp/a.png")));
	return true;
}

// Saving a tuning file while the game runs, first with a new value and then with a mistake.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoTuningTest, "Sumo.Tuning",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoTuningTest::RunTest(const FString& Parameters)
{
	FString Original;
	TestTrue(TEXT("The game finds its tuning"),
		FFileHelper::LoadFileToString(Original, *(FSumoTuning::DefaultFolder() / TEXT("default.json"))));
	const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectIntermediateDir()) / TEXT("TuningTest");
	IFileManager::Get().MakeDirectory(*Folder, true);
	TestEqual(TEXT("A copy of the show values"),
		IFileManager::Get().Copy(*(Folder / TEXT("show.json")), *(FSumoTuning::DefaultFolder() / TEXT("show.json"))),
		static_cast<uint32>(COPY_OK));
	const FString File = Folder / TEXT("default.json");
	const auto Save = [&Original, &File](const TCHAR* Walk)
	{
		return FFileHelper::SaveStringToFile(
			Original.Replace(TEXT("\"walk_speed\": { \"value\": 4.2"), Walk), *File);
	};

	TestTrue(TEXT("Saved"), Save(TEXT("\"walk_speed\": { \"value\": 4.2")));
	FSumoTuning Tuning(Folder);
	TestEqual(TEXT("No problem at first"), Tuning.GetProblem(), FString());
	TestFalse(TEXT("Nothing new"), Tuning.Update(1.0));

	TestTrue(TEXT("Saved"), Save(TEXT("\"walk_speed\": { \"value\": 8")));
	TestFalse(TEXT("Too soon to look again"), Tuning.Update(1.1));
	TestTrue(TEXT("New values"), Tuning.Update(1.3));
	TestTrue(TEXT("The new speed"), Tuning.GetRules().walk_speed == sumo::Fixed::FromInt(8));

	AddExpectedError(TEXT("walk_speed is 99"), EAutomationExpectedErrorFlags::Contains, 1);
	TestTrue(TEXT("Saved"), Save(TEXT("\"walk_speed\": { \"value\": 99")));
	TestFalse(TEXT("A mistake changes nothing"), Tuning.Update(2.0));
	TestTrue(TEXT("It says so"), Tuning.GetProblem().Contains(TEXT("walk_speed is 99")));
	TestTrue(TEXT("Still the good speed"), Tuning.GetRules().walk_speed == sumo::Fixed::FromInt(8));

	IFileManager::Get().Delete(*File);
	TestFalse(TEXT("A missing file changes nothing"), Tuning.Update(3.0));
	TestTrue(TEXT("Saved"), Save(TEXT("\"walk_speed\": { \"value\": 8")));
	TestTrue(TEXT("Back again"), Tuning.Update(4.0));
	TestEqual(TEXT("No problem at the end"), Tuning.GetProblem(), FString());

	// Presets, sliders and saving, on the same folder.
	const auto IndexOf = [&Tuning](const char* Name)
	{
		for (int32 Index = 0; Index < static_cast<int32>(Tuning.GetEntries().size()); ++Index)
		{
			if (Tuning.GetEntries()[Index].name == Name)
			{
				return Index;
			}
		}
		return -1;
	};
	FFileHelper::SaveStringToFile(TEXT("{ \"bounce\": 2, \"zoom\": 0.5 }"), *(Folder / TEXT("presets/big.json")));
	TestEqual(TEXT("No preset at first"), Tuning.GetPresetName(), FString(TEXT("default")));
	Tuning.NextPreset();
	TestEqual(TEXT("The preset"), Tuning.GetPresetName(), FString(TEXT("big")));
	TestTrue(TEXT("It changes a rule"), Tuning.GetRules().bounce == sumo::Fixed::FromInt(2));
	TestTrue(TEXT("And the show"), Tuning.GetShow().zoom == sumo::Fixed::FromRatio(1, 2));
	TestTrue(TEXT("Not the rest"), Tuning.GetRules().walk_speed == sumo::Fixed::FromInt(8));

	const int32 Recoil = IndexOf("recoil");
	TestFalse(TEXT("Recoil is as in the file"), Tuning.IsChanged(Recoil));
	Tuning.SetShare(Recoil, 0.5031);
	TestTrue(TEXT("A slider lands on a round number"), Tuning.GetRules().recoil == sumo::Fixed::FromRatio(505, 1000) ||
		Tuning.GetRules().recoil == sumo::Fixed::FromRatio(5, 10));
	const sumo::Fixed Slid = Tuning.GetRules().recoil;
	TestEqual(TEXT("The star for a change"), Tuning.GetPresetName(), FString(TEXT("big*")));
	TestTrue(TEXT("The change as text"), Tuning.DescribeChanges().Contains(TEXT("- recoil: 0.5")));

	TestEqual(TEXT("Saved under a new name"), Tuning.SavePreset(), FString(TEXT("mine-1")));
	FSumoTuning Later(Folder);
	Later.NextPreset();
	Later.NextPreset();
	TestEqual(TEXT("There after a restart"), Later.GetPresetName(), FString(TEXT("mine-1")));
	TestTrue(TEXT("With the same values"), Later.GetRules().recoil == Slid &&
		Later.GetRules().bounce == sumo::Fixed::FromInt(2) && Later.GetShow().zoom == sumo::Fixed::FromRatio(1, 2));
	Later.NextPreset();
	TestEqual(TEXT("And back to none"), Later.GetPresetName(), FString(TEXT("default")));
	TestTrue(TEXT("With the file's values"), Later.GetRules().bounce != sumo::Fixed::FromInt(2));

	IFileManager::Get().DeleteDirectory(*Folder, false, true);
	return true;
}

// Whole scripted matches of two and of four with the show running: it never touches the match,
// everything stays a real number, and the camera keeps everyone in the picture.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoShowTest, "Sumo.Show",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoShowTest::RunTest(const FString& Parameters)
{
	const FSumoTuning Tuning(FSumoTuning::DefaultFolder());
	const auto ShownIn = [](const sumo::LocalMatch& Match)
	{
		TArray<FVector> Shown;
		for (uint32 Player = 0; Player < Match.Current().players; ++Player)
		{
			Shown.Add(SumoUnits::ToWorld(Match.ShownPosition(Player)));
		}
		return Shown;
	};
	for (const uint32 Players : {2u, 4u})
	{
		for (const bool bOn : {true, false})
		{
			sumo::ShowTuning Values = Tuning.GetShow();
			Values.show = sumo::Fixed::FromInt(bOn ? 1 : 0);
			FSumoShow Show;
			Show.SetTuning(Values, sumo::SimTuning());
			sumo::LocalMatch Match(sumo::SimTuning(), Players);
			double Flattest = 1.0;
			double Highest = 0.0;
			bool bReal = true;
			bool bInPicture = true;
			while (Match.Current().tick < 600)
			{
				Match.Advance(1000000000 / 144, sumo::ScriptedInputs,
					[&Show, &Match](const sumo::SimEvent& Event) { Show.OnEvent(Event, Match.Current()); });
				const TArray<FVector> Shown = ShownIn(Match);
				Show.Update(1.0 / 144.0, Match.Current(), Shown);
				FSumoCameraPose Camera = Show.GetCamera(16.0 / 9.0);
				for (int32 Player = 0; Player < Shown.Num(); ++Player)
				{
					const FSumoPose& Pose = Show.GetPose(Player);
					bReal = bReal && !Pose.Location.ContainsNaN() && !Pose.Rotation.ContainsNaN() && !Pose.Scale.ContainsNaN();
					if (Match.Current().wrestlers[Player].out == 0)
					{
						Flattest = FMath::Min(Flattest, Pose.Scale.X);
						Highest = FMath::Max(Highest, Pose.Location.Z);
						bInPicture = bInPicture && WidthNeeded(Camera, Shown[Player]) < 1.0;
					}
				}
			}
			TestTrue(TEXT("The match is the same"), sumo::HashState(Match.Current()) ==
				(Players == 2 ? sumo::kScriptedMatchHash : sumo::kScriptedMatchOfFourHash));
			TestTrue(TEXT("Only real numbers"), bReal);
			TestTrue(TEXT("Everyone stays in the picture"), bInPicture);
			TestEqual(TEXT("Bellies get flat"), Flattest < 0.75, bOn);
			TestEqual(TEXT("They hop"), Highest > 10.0, bOn);
		}
	}

	// Someone who is out while others play on turns up on the bench, and jumps when they press.
	{
		FSumoShow Show;
		Show.SetTuning(Tuning.GetShow(), sumo::SimTuning());
		sumo::SimState State = sumo::StartState(3);
		State.wrestlers[1].out = 1;
		const FVector Shown[] = {SumoUnits::ToWorld(State.wrestlers[0].position), FVector(700.0, 0.0, 0.0),
			SumoUnits::ToWorld(State.wrestlers[2].position)};
		const auto Wait = [&](int32 Frames)
		{
			for (int32 Frame = 0; Frame < Frames; ++Frame)
			{
				Show.Update(1.0 / 60.0, State, Shown);
			}
		};
		Wait(30);
		TestTrue(TEXT("Falls first"), Show.GetPose(1).Location.Z < -100.0);
		Wait(180);
		const double Top = FSumoShow::BenchMiddle(0.0).Z;
		TestEqual(TEXT("Stands on the bench"), Show.GetPose(1).Location.Z, Top);
		TestTrue(TEXT("Outside the ring"), Show.GetPose(1).Location.Size2D() > 600.0);
		Show.Cheer(1);
		Wait(5);
		TestTrue(TEXT("Jumps"), Show.GetPose(1).Location.Z > Top + 10.0);

		// The hat stays in the picture for the whole jump, on wide screens too.
		for (const double Aspect : {4.0 / 3.0, 16.0 / 9.0, 21.0 / 9.0})
		{
			Wait(60);
			Show.Cheer(1);
			double Most = 0.0;
			for (int32 Frame = 0; Frame < 40; ++Frame)
			{
				Wait(1);
				const FVector Hat = Show.GetPose(1).Location + FVector(0.0, 0.0, 285.0);
				Most = FMath::Max(Most, WidthNeeded(Show.GetCamera(Aspect), Hat, Aspect));
			}
			TestTrue(FString::Printf(TEXT("The hat goes up to %.2f of the picture"), Most), Most < 0.92);
		}
		Show.Cheer(0);
		Wait(1);
		TestEqual(TEXT("Not someone who plays"), Show.GetPose(0).Location.Z, 0.0);
	}

	// Someone who lost their balance has no speed left, and still goes over the edge.
	{
		FSumoShow Show;
		Show.SetTuning(Tuning.GetShow(), sumo::SimTuning());
		sumo::SimState State = sumo::StartState();
		State.wrestlers[1].out = 1;
		State.wrestlers[1].position.x = sumo::SimTuning().ring_radius;
		const FVector Shown[] = {FVector::ZeroVector, SumoUnits::ToWorld(State.wrestlers[1].position)};
		for (int32 Frame = 0; Frame < 60; ++Frame)
		{
			Show.Update(1.0 / 60.0, State, Shown);
		}
		TestTrue(TEXT("Topples over"), Show.GetPose(1).Location.Z < -100.0);
	}

	// Everyone sees who has a mega belly: it is bigger and changes color.
	{
		FSumoShow Show;
		Show.SetTuning(Tuning.GetShow(), sumo::SimTuning());
		sumo::SimState State = sumo::StartState();
		State.wrestlers[0].mega = 100;
		State.wrestlers[0].grown = 100;
		State.wrestlers[1].perfects = 2;
		const FVector Shown[] = {SumoUnits::ToWorld(State.wrestlers[0].position), SumoUnits::ToWorld(State.wrestlers[1].position)};
		for (int32 Frame = 0; Frame < 60; ++Frame)
		{
			Show.Update(1.0 / 60.0, State, Shown);
		}
		TestTrue(TEXT("A bright belly"), Show.GetPose(0).Rainbow > 0.95 && Show.GetPose(1).Rainbow < 0.05);
		TestTrue(TEXT("A bigger one"), Show.GetPose(0).Mega > 0.95 && Show.GetPose(1).Mega < 0.01);
		TestTrue(FString::Printf(TEXT("All of them is as big as the match says, %.3f"), Show.GetPose(0).Size),
			FMath::Abs(Show.GetPose(0).Size - 1.3) < 0.01 && Show.GetPose(1).Size == 1.0 &&
			FMath::Abs(Show.GetPose(0).Scale.Z / Show.GetPose(1).Scale.Z - 1.3) < 0.05);
	}

	// A block, a step, and someone with nothing to block each look like themselves.
	{
		using EType = sumo::SimEvent::Type;
		const auto Look = [&Tuning](bool bGuards, uint32 Step, uint32 Recover, EType Type, FQuat& Rotation)
		{
			FSumoShow Show;
			Show.SetTuning(Tuning.GetShow(), sumo::SimTuning());
			sumo::SimState State = sumo::StartState();
			const FVector Shown[] = {SumoUnits::ToWorld(State.wrestlers[0].position), SumoUnits::ToWorld(State.wrestlers[1].position)};
			Show.Update(1.0 / 60.0, State, Shown);
			State.wrestlers[0].guard = bGuards ? 1 : 0;
			State.wrestlers[0].step = Step;
			State.wrestlers[0].recover = Recover;
			sumo::SimEvent Event;
			Event.type = Type;
			if (Step != sumo::Wrestler::kBlock)
			{
				State.wrestlers[0].velocity.y = Event.direction.y = sumo::Fixed::FromInt(1);
			}
			Show.OnEvent(Event, State);
			for (int32 Frame = 0; Frame < 8; ++Frame)
			{
				Show.Update(1.0 / 60.0, State, Shown);
			}
			Rotation = Show.GetPose(0).Rotation;
			return Show.GetPose(0);
		};
		FQuat Block;
		FQuat Step;
		FQuat Open;
		const FSumoPose Braced = Look(true, sumo::Wrestler::kBlock, 0, EType::kGuardStarted, Block);
		const FSumoPose Aside = Look(true, sumo::Wrestler::kStep, 0, EType::kGuardStarted, Step);
		Look(false, 0, 10, EType::kGuardMissed, Open);
		TestTrue(TEXT("A block makes a big belly"), Braced.BellySize > 1.1 && Aside.BellySize < 1.05);
		TestTrue(TEXT("A step hops"), Aside.Location.Z > 3.0 && Braced.Location.Z == 0.0);
		// P1 looks along x, and this step goes along y.
		TestTrue(TEXT("Leans back in a block"), Block.GetUpVector().X < -0.02);
		TestTrue(TEXT("Leans into a step"), Step.GetUpVector().Y > 0.05);
		TestTrue(TEXT("Hangs forward when nothing came"), Open.GetUpVector().X > 0.05);
	}

	// Whoever won the match hops until the next one, whatever the match does.
	{
		FSumoShow Show;
		Show.SetTuning(Tuning.GetShow(), sumo::SimTuning());
		sumo::SimState State = sumo::StartState();
		State.won_by = 1;
		State.wrestlers[1].out = 1;
		const FVector Shown[] = {FVector::ZeroVector, FVector(700.0, 0.0, 0.0)};
		int32 InTheAir = 0;
		for (int32 Frame = 0; Frame < 300; ++Frame)
		{
			Show.Update(1.0 / 60.0, State, Shown);
			InTheAir += Show.GetPose(0).Location.Z > 10.0 ? 1 : 0;
		}
		TestTrue(TEXT("The champion hops"), InTheAir > 150);
	}

	// One player alone knocks the other one out, and the second player joins during the fall.
	FSumoShow Show;
	Show.SetTuning(Tuning.GetShow(), sumo::SimTuning());
	sumo::LocalMatch Match;
	const auto Play = [&Show, &Match, &ShownIn]()
	{
		Match.Advance(1000000000 / 60, sumo::ScriptedInputs,
			[&Show, &Match](const sumo::SimEvent& Event) { Show.OnEvent(Event, Match.Current()); });
		Show.Update(1.0 / 60.0, Match.Current(), ShownIn(Match));
	};
	const auto Tipped = [&Show](int32 Player)
	{
		return FMath::RadiansToDegrees(FMath::Acos(Show.GetPose(Player).Rotation.GetUpVector().Z));
	};
	while (Match.Current().reset == 0 || Match.Current().reset > 30)
	{
		Play();
	}
	const int32 Loser = Match.Current().wrestlers[0].out != 0 ? 0 : 1;
	TestTrue(TEXT("Tumbles off the edge"), Tipped(Loser) > 45.0);
	Match.Restart();
	Show.Reset();
	Play();
	TestTrue(TEXT("Upright again"), Tipped(0) < 15.0 && Tipped(1) < 15.0);
	TestTrue(TEXT("On the floor"), Show.GetPose(0).Location.Z == 0.0 && Show.GetPose(1).Location.Z == 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoSynthTest, "Sumo.Synth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoSynthTest::RunTest(const FString& Parameters)
{
	const auto Loudness = [](const TArray<int16>& Samples)
	{
		double Sum = 0.0;
		for (const int16 Sample : Samples)
		{
			Sum += FMath::Square(static_cast<double>(Sample));
		}
		return FMath::Sqrt(Sum / FMath::Max(Samples.Num(), 1));
	};
	const TArray<int16> Pat = SumoSynth::Hit(0.1, 0.8, 1.0, 0.4);
	const TArray<int16> Boom = SumoSynth::Hit(1.5, 0.8, 1.0, 0.4);
	TestTrue(TEXT("A bigger hit is louder"), Loudness(Boom) > 2.0 * Loudness(Pat));
	TestTrue(TEXT("And longer"), Boom.Num() > 2 * Pat.Num());
	for (const TArray<int16>& Sound : {Pat, Boom, SumoSynth::Charge(0.7, 0.8, 1.0), SumoSynth::Launch(1.0, 0.8, 1.0),
			SumoSynth::Fall(0.8, 1.0), SumoSynth::Chirp(0.8, 1.0)})
	{
		TestTrue(TEXT("Something to hear"), Loudness(Sound) > 500.0);
		TestTrue(TEXT("Starts and ends without a click"),
			FMath::Abs(static_cast<int32>(Sound[0])) < 3000 && FMath::Abs(static_cast<int32>(Sound.Last())) < 300);
	}
	TestTrue(TEXT("No volume, no sound"), Loudness(SumoSynth::Hit(1.0, 0.0, 1.0, 0.4)) == 0.0);
	return true;
}

// Two matches in one process, over real sockets.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoUdpTest, "Sumo.Udp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoUdpTest::RunTest(const FString& Parameters)
{
	constexpr int32 Port = 47811;
	const TUniquePtr<FUdpTransport> HostLink = FUdpTransport::Host(Port);
	const TUniquePtr<FUdpTransport> JoinLink = FUdpTransport::Join(FString::Printf(TEXT("127.0.0.1:%d"), Port));
	// Empty and senseless packets at the front of the line must not block the rest.
	const uint8 Senseless[3] = {1, 2, 3};
	JoinLink->Send(Senseless, 0);
	JoinLink->Send(Senseless, sizeof(Senseless));
	JoinLink->Send(Senseless, 0);

	sumo::LockstepMatch First(*HostLink, 0);
	sumo::LockstepMatch Second(*JoinLink, 1);

	const auto Reached = [&First, &Second](uint32 Tick)
	{
		return First.Current().tick >= Tick && Second.Current().tick >= Tick;
	};
	const double GiveUpAt = FPlatformTime::Seconds() + 30.0;
	while (!Reached(1000) && FPlatformTime::Seconds() < GiveUpAt)
	{
		constexpr int64 Frame = 1000000000 / 60;
		First.Advance(Frame, [](uint32 Tick) { return sumo::ScriptedInputs(Tick)[0]; });
		Second.Advance(Frame, [](uint32 Tick) { return sumo::ScriptedInputs(Tick)[1]; });
	}
	TestTrue(TEXT("Both copies reached tick 1000"), Reached(1000));

	const uint32 Common = FMath::Min(First.Current().tick, Second.Current().tick);
	std::uint64_t FirstHash = 0;
	std::uint64_t SecondHash = 1;
	TestTrue(TEXT("Both know the same tick"),
		First.FindHash(Common, FirstHash) && Second.FindHash(Common, SecondHash));
	TestTrue(TEXT("The copies agree"), FirstHash == SecondHash);

	TestTrue(TEXT("A made-up address fails"),
		FUdpTransport::Join(TEXT("not an address"))->State() == sumo::LinkState::kFailed);
	return true;
}

#endif
