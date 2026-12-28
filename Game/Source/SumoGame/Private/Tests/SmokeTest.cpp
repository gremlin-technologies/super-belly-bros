#include "CoreMinimal.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SumoControls.h"
#include "SumoLaunchOptions.h"
#include "SumoTuning.h"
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

	// Unplugged in the middle of a press, and plugged back in.
	Controls.HandleKeyDownEvent(Slate, KeyOn(1, EKeys::Gamepad_FaceButton_Bottom));
	Push(1, EKeys::Gamepad_LeftX, 1.0f);
	Controls.Forget(Second);
	TestTrue(TEXT("Nothing stays held on it"), Controls.Read(Second) == sumo::SimInput());
	TestTrue(TEXT("Its press doesn't count any more"), Controls.TakeBellyPresses().IsEmpty());
	TestTrue(TEXT("The others are still held"), Controls.Read(First) == FSumoControls::FromStick(1.0, 0.0, false));

	Controls.Release();
	TestTrue(TEXT("Everything let go"), Controls.ReadAny() == sumo::SimInput());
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
	TestTrue(TEXT("The new speed"), Tuning.GetValues().walk_speed == sumo::Fixed::FromInt(8));

	AddExpectedError(TEXT("walk_speed is 99"), EAutomationExpectedErrorFlags::Contains, 1);
	TestTrue(TEXT("Saved"), Save(TEXT("\"walk_speed\": { \"value\": 99")));
	TestFalse(TEXT("A mistake changes nothing"), Tuning.Update(2.0));
	TestTrue(TEXT("It says so"), Tuning.GetProblem().Contains(TEXT("walk_speed is 99")));
	TestTrue(TEXT("Still the good speed"), Tuning.GetValues().walk_speed == sumo::Fixed::FromInt(8));

	IFileManager::Get().Delete(*File);
	TestFalse(TEXT("A missing file changes nothing"), Tuning.Update(3.0));
	TestTrue(TEXT("Saved"), Save(TEXT("\"walk_speed\": { \"value\": 8")));
	TestTrue(TEXT("Back again"), Tuning.Update(4.0));
	TestEqual(TEXT("No problem at the end"), Tuning.GetProblem(), FString());
	IFileManager::Get().DeleteDirectory(*Folder, false, true);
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
