#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SumoControls.h"
#include "SumoLaunchOptions.h"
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
	const sumo::SimInput UpRight = SumoControls::FromStick(1.0, 1.0, true);
	TestEqual(TEXT("Right is along x"), static_cast<int32>(UpRight.move_x), 127);
	TestEqual(TEXT("Up the screen is against y"), static_cast<int32>(UpRight.move_y), -127);
	TestEqual(TEXT("Belly button"), static_cast<int32>(UpRight.buttons), static_cast<int32>(sumo::SimInput::kBelly));

	const sumo::SimInput TooFar = SumoControls::FromStick(-2.0, 0.5, false);
	TestEqual(TEXT("Stick and key together stop at full"), static_cast<int32>(TooFar.move_x), -127);
	TestEqual(TEXT("Half a stick"), static_cast<int32>(TooFar.move_y), -64);
	TestEqual(TEXT("No button"), static_cast<int32>(TooFar.buttons), 0);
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
	TestEqual(TEXT("Picture"), FSumoLaunchOptions::Parse(TEXT("--picture /tmp/a.png")).PictureFile,
		FString(TEXT("/tmp/a.png")));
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
