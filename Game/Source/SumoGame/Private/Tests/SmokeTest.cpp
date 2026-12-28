#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SumoControls.h"

#include "sumo/KnownHashes.h"
#include "sumo/LocalMatch.h"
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

#endif
