#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SumoActing.h"
#include "SumoShow.h"

#include "sumo/Sim.h"

#if WITH_DEV_AUTOMATION_TESTS

// Everything that can happen to a wrestler has a face that fits, only one mouth shows at a time,
// and no bone ever gets a number that would make the model explode.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoActingTest, "Sumo.Acting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoActingTest::RunTest(const FString& Parameters)
{
	using EMouth = FSumoActing::EMouth;
	using EEyes = FSumoActing::EEyes;
	using EType = sumo::SimEvent::Type;
	const sumo::SimTuning Rules;
	struct FHeard
	{
		EType Type;
		int32 Player;
	};

	const auto Check = [&](const TCHAR* What, EMouth Mouth, EEyes Eyes, TFunctionRef<void(sumo::SimState&, sumo::Wrestler&)> Set,
		std::initializer_list<FHeard> Before = {})
	{
		FSumoShow Show;
		Show.SetTuning(sumo::ShowTuning(), Rules);
		FSumoActing Acting;
		sumo::SimState State = sumo::StartState();
		for (const FHeard& Heard : Before)
		{
			sumo::SimEvent Event;
			Event.type = Heard.Type;
			Event.player = static_cast<uint8>(Heard.Player);
			Event.other = static_cast<uint8>(1 - Heard.Player);
			Event.strength = sumo::Fixed::FromInt(1);
			Acting.OnEvent(Event, State);
		}
		Set(State, State.wrestlers[0]);
		const FVector Shown[] = {FVector(-200.0, 0.0, 0.0), FVector(200.0, 0.0, 0.0)};
		// Uneven frames, as when the machine is busy.
		for (const double Seconds : {0.016, 0.008, 0.1, 0.0, 0.016, 0.016})
		{
			Show.Update(Seconds, State, Shown);
			const FSumoPose* Poses[] = {&Show.GetPose(0), &Show.GetPose(1)};
			Acting.Update(Seconds, State, Rules, Poses);
		}
		TestTrue(FString::Printf(TEXT("The mouth of someone who %s is %s"), What, *FSumoActing::MouthBone(Acting.GetMouth(0)).ToString()),
			Acting.GetMouth(0) == Mouth);
		TestTrue(FString::Printf(TEXT("The eyes of someone who %s"), What), Acting.GetEyes(0) == Eyes);
		int32 Mouths = 0;
		for (const TPair<FName, FTransform>& Bone : Acting.GetAct(0).Bones)
		{
			TestTrue(FString::Printf(TEXT("%s of someone who %s"), *Bone.Key.ToString(), What),
				!Bone.Value.ContainsNaN() && Bone.Value.GetTranslation().Size() < 100.0 && Bone.Value.GetScale3D().GetMax() < 1.6);
			Mouths += Bone.Key.ToString().StartsWith(TEXT("mouth_")) && Bone.Value.GetScale3D().X > 0.1;
		}
		TestEqual(FString::Printf(TEXT("Mouths of someone who %s"), What), Mouths, 1);
		// Which way the model faces after that, in the world. The camera looks from +Y.
		const FVector Ahead = Acting.GetAct(0).Bones.Find(TEXT("root"))->GetRotation().RotateVector(FVector(0.0, 1.0, 0.0));
		return Show.GetPose(0).Rotation.RotateVector(FVector(Ahead.Y, -Ahead.X, 0.0)).Y;
	};

	Check(TEXT("stands"), EMouth::Calm, EEyes::Open, [](sumo::SimState&, sumo::Wrestler&) {});
	Check(TEXT("walks"), EMouth::Calm, EEyes::Open, [](sumo::SimState&, sumo::Wrestler& It) { It.velocity.x = sumo::Fixed::FromInt(3); });
	Check(TEXT("winds up"), EMouth::Grit, EEyes::Open, [](sumo::SimState&, sumo::Wrestler& It) { It.charge = 30; });
	Check(TEXT("flies belly first"), EMouth::Grit, EEyes::Open, [](sumo::SimState&, sumo::Wrestler& It) { It.launch = 5; });
	Check(TEXT("hits"), EMouth::Grit, EEyes::Open, [](sumo::SimState&, sumo::Wrestler& It) { It.pause = 5; }, {{EType::kBellyHit, 0}});
	Check(TEXT("is hit"), EMouth::Shock, EEyes::Ouch, [](sumo::SimState&, sumo::Wrestler& It) { It.pause = 5; }, {{EType::kBellyHit, 1}});
	Check(TEXT("is sent flying"), EMouth::Shock, EEyes::Open, [](sumo::SimState&, sumo::Wrestler& It) { It.recover = 9; }, {{EType::kBellyHit, 1}});
	Check(TEXT("hit someone and slides back"), EMouth::Smug, EEyes::Open,
		[](sumo::SimState&, sumo::Wrestler& It) { It.recover = 9; }, {{EType::kBellyHit, 0}});

	// The match sends the block first, and then a hit that names the launcher as the driver.
	Check(TEXT("runs into a block"), EMouth::Shock, EEyes::Open,
		[](sumo::SimState&, sumo::Wrestler& It) { It.pause = 5; }, {{EType::kBlocked, 1}, {EType::kBellyHit, 0}});
	Check(TEXT("bounces off a block"), EMouth::Worry, EEyes::Open,
		[](sumo::SimState&, sumo::Wrestler& It) { It.recover = 9; }, {{EType::kBlocked, 1}, {EType::kBellyHit, 0}});
	Check(TEXT("runs into a perfect block"), EMouth::Shock, EEyes::Ouch,
		[](sumo::SimState&, sumo::Wrestler& It) { It.pause = 5; }, {{EType::kPerfectBlock, 1}, {EType::kBellyHit, 0}});
	Check(TEXT("is thrown back by a perfect block"), EMouth::Shock, EEyes::Open,
		[](sumo::SimState&, sumo::Wrestler& It) { It.recover = 9; }, {{EType::kPerfectBlock, 1}, {EType::kBellyHit, 0}});
	Check(TEXT("holds a hit"), EMouth::Pressed, EEyes::Open,
		[](sumo::SimState&, sumo::Wrestler& It) { It.pause = 5; }, {{EType::kBlocked, 0}, {EType::kBellyHit, 1}});
	Check(TEXT("held it perfectly"), EMouth::Smug, EEyes::Happy,
		[](sumo::SimState&, sumo::Wrestler& It) { It.recover = 9; }, {{EType::kPerfectBlock, 0}, {EType::kBellyHit, 1}});
	Check(TEXT("lost to a perfect bump"), EMouth::Shock, EEyes::Open,
		[](sumo::SimState&, sumo::Wrestler& It) { It.recover = 9; }, {{EType::kPerfectBump, 1}, {EType::kBellyHit, 1}});

	Check(TEXT("missed"), EMouth::Worry, EEyes::Open, [](sumo::SimState&, sumo::Wrestler& It) { It.recover = 9; }, {{EType::kMissed, 0}});
	Check(TEXT("teeters"), EMouth::Worry, EEyes::Open, [](sumo::SimState&, sumo::Wrestler& It) { It.teeter = 20; });
	Check(TEXT("blocks"), EMouth::Pressed, EEyes::Open, [](sumo::SimState&, sumo::Wrestler& It) { It.guard = 5; It.step = sumo::Wrestler::kBlock; });
	Check(TEXT("steps aside"), EMouth::Smug, EEyes::Open, [](sumo::SimState&, sumo::Wrestler& It) { It.guard = 5; It.step = sumo::Wrestler::kStep; });
	Check(TEXT("did it perfectly"), EMouth::Smug, EEyes::Happy, [](sumo::SimState&, sumo::Wrestler&) {}, {{EType::kPerfectBlock, 0}});
	Check(TEXT("is ridiculous"), EMouth::Mad, EEyes::Open, [](sumo::SimState&, sumo::Wrestler& It) { It.ridiculous = 200; });
	Check(TEXT("falls"), EMouth::Shock, EEyes::Open, [](sumo::SimState&, sumo::Wrestler& It) { It.out = 1; });
	const double Facing = Check(TEXT("wins"), EMouth::Laugh, EEyes::Happy,
		[](sumo::SimState& State, sumo::Wrestler& It) { State.reset = 60; State.wrestlers[1].out = 1; It.launch = 5; });
	TestTrue(FString::Printf(TEXT("The winner turns to the camera, %.2f"), Facing), Facing > 0.9);
	return true;
}

#endif
