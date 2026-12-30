#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SumoShow.h"
#include "SumoWardrobe.h"

#if WITH_DEV_AUTOMATION_TESTS

// Everyone picks for themselves, a look survives being written down, and on any screen the
// wrestlers stand over their own lists.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoWardrobeTest, "Sumo.Wardrobe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoWardrobeTest::RunTest(const FString& Parameters)
{
	// Devices that no real one has, so nothing saved gets in the way.
	constexpr int32 One = 9001;
	constexpr int32 Other = 9002;
	FSumoWardrobe Wardrobe;
	Wardrobe.Enter(One, 0);
	Wardrobe.Enter(Other, 1);
	TestTrue(TEXT("A look of their own"), Wardrobe.LookOf(One) == FSumoLook::Starting(0) &&
		Wardrobe.LookOf(Other) == FSumoLook::Starting(1));

	TestFalse(TEXT("Another line changes nothing"), Wardrobe.Move(One, 0, 2));
	TestTrue(TEXT("The shoes"), Wardrobe.LineOf(One) == ESumoPick::Shoes);
	TestTrue(TEXT("Others"), Wardrobe.Move(One, 1, 0));
	TestEqual(TEXT("The next ones"), Wardrobe.LookOf(One).Get(ESumoPick::Shoes), 1);
	TestEqual(TEXT("The head stays"), Wardrobe.LookOf(One).Get(ESumoPick::Head), 0);
	TestTrue(TEXT("The other one keeps everything"), Wardrobe.LookOf(Other) == FSumoLook::Starting(1));
	Wardrobe.Move(One, 0, -3);
	TestTrue(TEXT("Up from the top is the arena, at the bottom"), Wardrobe.LineOf(One) == ESumoPick::Count);
	Wardrobe.Enter(One, 3);
	TestEqual(TEXT("They keep it when they come back"), Wardrobe.LookOf(One).Get(ESumoPick::Shoes), 1);

	constexpr int32 Spare = 9003;
	Wardrobe.TakeOver(Spare, One);
	TestTrue(TEXT("Another controller, the same wrestler"), Wardrobe.LookOf(Spare) == Wardrobe.LookOf(One));

	for (int32 Round = 0; Round < 50; ++Round)
	{
		const FSumoLook Before = Wardrobe.LookOf(One);
		Wardrobe.Shuffle(One);
		const FSumoLook& Now = Wardrobe.LookOf(One);
		FSumoLook Read;
		bool bGood = FSumoWardrobe::FromText(FSumoWardrobe::ToText(Now), Read) && Read == Now;
		for (int32 Index = 0; Index < FSumoLook::PickCount; ++Index)
		{
			const int32 Choice = Now.Picks[Index];
			bGood = bGood && Choice >= 0 && Choice < FSumoLook::CountOf(static_cast<ESumoPick>(Index)) && Choice != Before.Picks[Index];
		}
		TestTrue(FString::Printf(TEXT("A surprise, %s"), *FSumoWardrobe::ToText(Now)), bGood);
	}
	FSumoLook Look = FSumoLook::Starting(2);
	for (const TCHAR* Text : {TEXT(""), TEXT("Block"), TEXT("Block Tutu Boots 5F3A28 22202C Moonwalk")})
	{
		TestFalse(TEXT("Not a look"), FSumoWardrobe::FromText(Text, Look));
	}
	TestTrue(TEXT("It changed nothing"), Look == FSumoLook::Starting(2));

	for (const double Aspect : {4.0 / 3.0, 16.0 / 9.0, 21.0 / 9.0})
	{
		const FSumoCameraPose Camera = FSumoWardrobe::Camera(Aspect);
		// The size of the screens in this picture, as SSumoScreens draws them.
		const double Pixels = FMath::Max(1920.0, 1080.0 * Aspect);
		const auto Seen = [&](const FVector& Point)
		{
			const FVector From = Camera.Rotation.Quaternion().Inverse().RotateVector(Point - Camera.Location);
			const double Scale = 0.5 * Pixels / (From.X * FMath::Tan(FMath::DegreesToRadians(0.5 * Camera.FieldOfView)));
			return FVector2D(From.Y * Scale, From.Z * Scale);
		};
		for (int32 Seat = 0; Seat < 4; ++Seat)
		{
			const FSumoPose Pose = FSumoWardrobe::Spot(Seat);
			const FVector2D Belly = Seen(Pose.Location + FVector(0.0, 0.0, 80.0));
			const FVector2D Feet = Seen(Pose.Location);
			const FVector2D Hair = Seen(Pose.Location + FVector(0.0, 0.0, 226.0));
			TestTrue(FString::Printf(TEXT("Seat %d at %.2f: %.0f aside, feet at %.0f and hair at %.0f"), Seat, Aspect, Belly.X, Feet.Y, Hair.Y),
				FMath::Abs(Belly.X - 436.0 * (Seat - 1.5)) < 12.0 && Feet.Y > -160.0 && Hair.Y < 470.0);
			TestTrue(TEXT("They look at the camera"), Pose.Rotation.RotateVector(FVector(1.0, 0.0, 0.0)).Y > 0.99);
		}
	}
	return true;
}

#endif
