#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "sumo/KnownHashes.h"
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
	// Planted on purpose: this must turn the Unreal run red.
	TestTrue(TEXT("Planted failure"), false);
	return true;
}

#endif
