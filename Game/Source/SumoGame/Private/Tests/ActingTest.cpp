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
	Check(TEXT("has a mega belly"), EMouth::Mad, EEyes::Open, [](sumo::SimState&, sumo::Wrestler& It) { It.mega = 200; });
	Check(TEXT("falls"), EMouth::Shock, EEyes::Open, [](sumo::SimState&, sumo::Wrestler& It) { It.out = 1; });
	const double Facing = Check(TEXT("wins"), EMouth::Laugh, EEyes::Happy,
		[](sumo::SimState& State, sumo::Wrestler& It) { State.reset = 60; State.wrestlers[1].out = 1; It.launch = 5; });
	TestTrue(FString::Printf(TEXT("The winner turns to the camera, %.2f"), Facing), Facing > 0.9);

	// Nobody's arms flicker while they dance, in any clothes and with any belly.
	for (int32 Clothes = 0; Clothes < FSumoLook::CountOf(ESumoPick::Body); ++Clothes)
	{
		for (int32 Dance = 0; Dance < FSumoLook::CountOf(ESumoPick::Dance); ++Dance)
		{
			for (const uint32 Mega : {0u, 200u})
			{
				FSumoShow Party;
				Party.SetTuning(sumo::ShowTuning(), Rules);
				FSumoActing Dancer;
				FSumoLook Look;
				Look.Change(ESumoPick::Body, Clothes);
				Look.Change(ESumoPick::Dance, Dance);
				Dancer.SetLook(0, Look);
				sumo::SimState Won = sumo::StartState();
				Won.wrestlers[0].mega = Won.wrestlers[0].grown = Mega;
				Won.wrestlers[1].out = 1;
				Won.reset = 60;
				double Fastest = 0.0;
				FQuat Last[2];
				for (int32 Frame = 0; Frame < 300; ++Frame)
				{
					const FVector Shown[] = {FVector(-200.0, 0.0, 0.0), FVector(200.0, 0.0, 0.0)};
					Party.Update(1.0 / 60.0, Won, Shown);
					const FSumoPose* Poses[] = {&Party.GetPose(0), &Party.GetPose(1)};
					Dancer.Update(1.0 / 60.0, Won, Rules, Poses);
					const TMap<FName, FTransform>& Bones = Dancer.GetAct(0).Bones;
					const FQuat Now[] = {
						Bones.Find(TEXT("upperarm_l"))->GetRotation() * Bones.Find(TEXT("lowerarm_l"))->GetRotation(),
						Bones.Find(TEXT("upperarm_r"))->GetRotation() * Bones.Find(TEXT("lowerarm_r"))->GetRotation()};
					for (int32 Side = 0; Side < 2; ++Side)
					{
						Fastest = Frame > 0 ? FMath::Max(Fastest, FMath::RadiansToDegrees(Now[Side].AngularDistance(Last[Side]))) : 0.0;
						Last[Side] = Now[Side];
					}
				}
				TestTrue(FString::Printf(TEXT("Clothes %d, dance %d, mega %d: an arm turns %.0f degrees in a frame"),
					Clothes, Dance, static_cast<int32>(Mega), Fastest), Fastest < 45.0);
			}
		}
	}

	// The more damage, the more beat up they look, and nobody takes it along to the next round.
	FSumoShow Show;
	Show.SetTuning(sumo::ShowTuning(), Rules);
	FSumoActing Acting;
	sumo::SimState State = sumo::StartState();
	const auto Stages = [&](int32 Percent)
	{
		State.wrestlers[0].damage = sumo::Fixed::FromRatio(Percent, 100);
		const FVector Shown[] = {FVector(-200.0, 0.0, 0.0), FVector(200.0, 0.0, 0.0)};
		const FSumoPose* Poses[] = {&Show.GetPose(0), &Show.GetPose(1)};
		for (int32 Frame = 0; Frame < 60; ++Frame)
		{
			Show.Update(1.0 / 60.0, State, Shown);
			Acting.Update(1.0 / 60.0, State, Rules, Poses);
		}
		int32 Count = 0;
		for (int32 Stage = 0; Stage < FSumoActing::Bruises; ++Stage)
		{
			const double Bruise = Acting.GetBruise(0, Stage);
			TestTrue(FString::Printf(TEXT("At %d%% stage %d shows all or nothing, %.3f"), Percent, Stage, Bruise),
				Bruise < 0.02 || FMath::Abs(Bruise - 1.0) < 0.02);
			Count += Bruise > 0.5;
		}
		return Count;
	};
	const auto SizeOf = [&Acting](const TCHAR* Bone) { return Acting.GetAct(0).Bones.Find(Bone)->GetScale3D().GetMax(); };
	const auto ShapeOf = [&Acting](const TCHAR* Shape) { return *Acting.GetAct(0).Shapes.Find(Shape); };
	TestEqual(TEXT("Fresh"), Stages(0), 0);
	TestTrue(TEXT("Nothing hurts"), SizeOf(TEXT("nose_plaster")) < 0.1 && SizeOf(TEXT("lump_l")) < 0.1 &&
		SizeOf(TEXT("stars")) < 0.1 && SizeOf(TEXT("tooth_grit")) > 0.9 && ShapeOf(TEXT("no_strip")) > 0.9);
	TestEqual(TEXT("After a hit"), Stages(30), 1);
	TestTrue(TEXT("A plaster"), SizeOf(TEXT("nose_plaster")) > 0.9 && SizeOf(TEXT("lump_l")) < 0.1 && ShapeOf(TEXT("no_strip")) < 0.1);
	TestEqual(TEXT("After three"), Stages(60), 2);
	TestTrue(TEXT("A lump"), SizeOf(TEXT("lump_l")) > 0.9 && SizeOf(TEXT("black_eye")) > 0.9 && ShapeOf(TEXT("no_cross")) > 0.9);
	TestEqual(TEXT("After four"), Stages(90), 3);
	TestTrue(TEXT("A tooth is gone"), SizeOf(TEXT("tooth_grit")) < 0.1 && ShapeOf(TEXT("no_cross")) < 0.1 && ShapeOf(TEXT("messy")) > 0.9);
	TestEqual(TEXT("At the most"), Stages(150), 4);
	TestTrue(TEXT("Stars"), SizeOf(TEXT("stars")) > 0.9);
	TestEqual(TEXT("The other one feels nothing"), static_cast<int32>(Acting.GetBruise(1, 0)), 0);
	TestEqual(TEXT("In a new round"), Stages(0), 0);
	return true;
}

#endif
