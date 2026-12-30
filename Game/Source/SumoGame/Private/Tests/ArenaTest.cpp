#include "Components/SkeletalMeshComponent.h"
#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkinnedAssetCommon.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "SumoArena.h"
#include "SumoPlace.h"
#include "SumoShow.h"
#include "SumoStage.h"
#include "SumoUnits.h"
#include "SumoWardrobe.h"

#include "sumo/Sim.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
// What the game told a material, or -1.
double Told(const USkeletalMeshComponent* Model, const TCHAR* What)
{
	float Value = 0.0f;
	const UMaterialInstanceDynamic* Dye = Cast<UMaterialInstanceDynamic>(Model->GetMaterial(0));
	return Dye && Dye->GetScalarParameterValue(FHashedMaterialParameterInfo(What), Value) ? Value : -1.0;
}

// Where the material cuts the top off, in centimeters.
double CutOf(const USkeletalMeshComponent* Top, const TCHAR* Which)
{
	return 1000.0 * Told(Top, Which);
}

// How far the edge under the top reaches, at its nearest and at its furthest. This does what the
// material does on the graphics card: it moves the points straight out, and shows only some of them.
FVector2D EdgeOf(const USkeletalMeshComponent* Model)
{
	const FSkeletalMeshLODRenderData& Data = Model->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0];
	const FPositionVertexBuffer& Points = Data.StaticVertexBuffers.PositionVertexBuffer;
	const FStaticMeshVertexBuffer& Numbers = Data.StaticVertexBuffers.StaticMeshVertexBuffer;
	const double Wide = Told(Model, TEXT("Wide"));
	const double Broken = Told(Model, TEXT("Broken"));
	TArray<FVector> Shown;
	for (uint32 Index = 0; Index < Points.GetNumVertices(); ++Index)
	{
		const FVector Point(Points.VertexPosition(Index));
		// Blue and `player` are the second pair.
		if (FMath::Abs(Numbers.GetVertexUV(Index, 1).Y - Broken) < 0.5)
		{
			Shown.Add(Point + Wide * Point.GetSafeNormal2D());
		}
	}
	// The furthest point in each direction, close under the top.
	constexpr int32 Ways = 36;
	double Furthest[Ways] = {};
	for (const FVector& Point : Shown)
	{
		if (Point.Z > -12.0)
		{
			const int32 Way = FMath::FloorToInt32((FMath::Atan2(Point.Y, Point.X) / UE_DOUBLE_TWO_PI + 0.5) * Ways) % Ways;
			Furthest[Way] = FMath::Max(Furthest[Way], Point.Size2D());
		}
	}
	FVector2D Edge(1.0e6, 0.0);
	for (const double Far : Furthest)
	{
		Edge = FVector2D(FMath::Min(Edge.X, Far), FMath::Max(Edge.Y, Far));
	}
	return Edge;
}
}

// Both arenas are whole, their edges are where the match lets wrestlers fall, whatever the size of
// the ring, and whoever watches moves.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoArenaTest, "Sumo.Arena",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoArenaTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};
	ASumoArena* Arena = World->SpawnActor<ASumoArena>();
	if (!TestTrue(TEXT("There are models"), Arena && Arena->LoadStages()))
	{
		return false;
	}

	const sumo::SimTuning Rules;
	for (int32 Index = 0; Index < static_cast<int32>(ESumoPlace::Count); ++Index)
	{
		const ESumoPlace Place = static_cast<ESumoPlace>(Index);
		const FString Name = SumoPlace::NameOf(Place);
		Arena->SetPlace(Place);
		const ASumoStage* Stage = Arena->GetStage();
		if (!TestTrue(Name + TEXT(" shows"), Stage && Stage->GetPlace() == Place && !Stage->IsHidden()))
		{
			return false;
		}
		for (const uint32 Players : {2u, 3u, 4u})
		{
			sumo::Ring Ring;
			Ring.radius = sumo::RingRadius(Players, Rules);
			Arena->FitAround(Ring.radius);
			// Down to the smallest one.
			while (true)
			{
				Arena->ShowRing(Ring, 0.0);
				const double Wanted = SumoUnits::ToCentimeters(Ring.radius);
				const bool bBroken = Ring.radius < sumo::RingRadius(Players, Rules);
				const FVector2D Edge = EdgeOf(Stage->GetEdge());
				TestTrue(FString::Printf(TEXT("%s: a ring of %.0f is drawn from %.1f to %.1f"), *Name, Wanted, Edge.X, Edge.Y),
					Edge.X > Wanted - 10.0 && Edge.Y < Wanted + 10.0);
				// The top goes all the way to a break, and a bit under the rim of a whole ring.
				const double Cut = CutOf(Stage->GetTop(), TEXT("Outer"));
				TestTrue(FString::Printf(TEXT("%s: the top of a ring of %.0f is cut at %.1f"), *Name, Wanted, Cut),
					bBroken ? FMath::Abs(Cut - Wanted) < 0.5 : Cut > Wanted - 54.0 && Cut < Wanted - 35.0);
				if (Ring.radius <= Rules.shrink_least)
				{
					break;
				}
				Ring.radius = sumo::Max(Ring.radius - Rules.shrink_step, Rules.shrink_least);
			}
			// A bench and everyone's way down are outside of the ring, and inside of what's around it.
			const double Whole = SumoUnits::ToCentimeters(sumo::RingRadius(Players, Rules));
			const FSumoSurroundings Around = ASumoStage::GetSurroundings(Place, Whole);
			TestTrue(Name + TEXT(" has room for the bench"), Around.Furthest > FSumoShow::BenchMiddle(Whole).Size2D() + 65.0);
			TestTrue(Name + TEXT(" is lower than the ring"), Around.Floor < -80.0);
		}

		// The part that warns is a ring of its own, which drops in one piece and is gone after that.
		sumo::Ring Warning;
		Warning.radius = Rules.ring_radius;
		Warning.next = Rules.ring_radius - Rules.shrink_step;
		Warning.warns = true;
		const double Next = SumoUnits::ToCentimeters(Warning.next);
		Arena->FitAround(Rules.ring_radius);
		sumo::Ring Whole;
		Whole.radius = Rules.ring_radius;
		Arena->ShowRing(Whole, 0.0);
		const USkeletalMeshComponent* Loose = Stage->GetLooseTop();
		TestFalse(Name + TEXT(" is whole"), Loose->IsVisible());
		Arena->ShowRing(Warning, 1.0);
		TestTrue(Name + TEXT(" warns"), Loose->IsVisible());
		TestTrue(Name + TEXT(" keeps the part that stays"), FMath::Abs(CutOf(Stage->GetTop(), TEXT("Outer")) - Next) < 0.5);
		TestTrue(Name + TEXT(" loses the rest"), FMath::Abs(CutOf(Loose, TEXT("Inner")) - Next) < 0.5);
		Arena->DropEdge(Next);
		const double Before = Loose->GetComponentLocation().Z;
		Arena->Update(0.5);
		TestTrue(Name + TEXT(" drops it"), Loose->IsVisible() && Loose->GetComponentLocation().Z < Before - 20.0);
		Arena->Update(2.0);
		TestFalse(Name + TEXT(" is rid of it"), Loose->IsVisible());

		// Nothing here takes up room that the wrestlers need, or has a shape. Either can stop the game.
		TArray<USkeletalMeshComponent*> Models;
		Stage->GetComponents(Models);
		TestTrue(Name + TEXT(" has all its models"), Models.Num() >= 7);
		for (const USkeletalMeshComponent* Model : Models)
		{
			using ECached = decltype(Model->SkinCacheUsage)::ElementType;
			TestTrue(Model->GetName() + TEXT(" stays out of the skin cache"),
				Model->SkinCacheUsage.Num() > 0 && Model->SkinCacheUsage[0] == ECached::Disabled);
			TestEqual(Model->GetName() + TEXT(" has no shapes"), Model->GetSkeletalMeshAsset()->GetMorphTargets().Num(), 0);
		}

		// Everyone who watches is on a bone that the game moves.
		USkeletalMeshComponent* Around = const_cast<USkeletalMeshComponent*>(Stage->GetAround());
		const FName Fan = Place == ESumoPlace::Cookie ? TEXT("fan_0") : TEXT("crowd_0");
		if (TestTrue(Name + TEXT(" has people"), Around->GetBoneIndex(Fan) != INDEX_NONE))
		{
			double Lowest = 1.0e6;
			double Highest = -1.0e6;
			Arena->Excite(1.5);
			for (int32 Frame = 0; Frame < 60; ++Frame)
			{
				Arena->Update(1.0 / 60.0);
				Around->TickAnimation(1.0f / 60.0f, false);
				Around->RefreshBoneTransforms();
				const double High = Around->GetBoneLocation(Fan, EBoneSpaces::WorldSpace).Z;
				Lowest = FMath::Min(Lowest, High);
				Highest = FMath::Max(Highest, High);
			}
			TestTrue(FString::Printf(TEXT("%s: they jump %.0f high"), *Name, Highest - Lowest), Highest - Lowest > 8.0 && Highest - Lowest < 90.0);
		}
		TestEqual(TEXT("Saved and read again"), static_cast<int32>([Place]()
		{
			ESumoPlace Read = ESumoPlace::Count;
			SumoPlace::FromId(SumoPlace::IdOf(Place), Read);
			return Read;
		}()), Index);
	}
	ESumoPlace Same = ESumoPlace::Cookie;
	TestFalse(TEXT("No such place"), SumoPlace::FromId(TEXT("Moon"), Same));
	TestTrue(TEXT("It changed nothing"), Same == ESumoPlace::Cookie);

	// The arena is the last line of everyone's list, and there's one for all of them.
	constexpr int32 One = 9101;
	constexpr int32 Other = 9102;
	FSumoWardrobe Wardrobe;
	Wardrobe.Enter(One, 0);
	Wardrobe.Enter(Other, 1);
	Wardrobe.Move(One, 0, -1);
	const ESumoPlace First = Wardrobe.GetPlace();
	TestFalse(TEXT("The look stays"), Wardrobe.Move(One, 1, 0));
	TestTrue(TEXT("Another arena"), Wardrobe.GetPlace() != First && Wardrobe.LookOf(One) == FSumoLook::Starting(0));
	Wardrobe.Shuffle(One);
	TestTrue(TEXT("A surprise is for the wrestler alone"), Wardrobe.GetPlace() != First);
	Wardrobe.Move(Other, 0, -1);
	Wardrobe.Move(Other, 1, 0);
	TestTrue(TEXT("Anyone can change it back"), Wardrobe.GetPlace() == First);
	return true;
}

// Whoever goes over the edge ends up where the picture says: on the floor of the hall, or in the milk.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoFallsTest, "Sumo.Falls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoFallsTest::RunTest(const FString& Parameters)
{
	const double Whole = SumoUnits::ToCentimeters(sumo::SimTuning().ring_radius);
	for (int32 Index = 0; Index < static_cast<int32>(ESumoPlace::Count); ++Index)
	{
		const ESumoPlace Place = static_cast<ESumoPlace>(Index);
		const FString Name = SumoPlace::NameOf(Place);
		const FSumoSurroundings Around = ASumoStage::GetSurroundings(Place, Whole);
		{
			// Three of them. The second goes out, and then the ring gets smaller.
			FSumoShow Show;
			sumo::SimTuning Rules;
			Rules.shrink_after = sumo::Fixed::FromInt(1);
			sumo::ShowTuning Values;
			Values.show = sumo::Fixed::FromInt(1);
			Show.SetTuning(Values, Rules);
			sumo::SimState State = sumo::StartState(3);
			const double Start = SumoUnits::ToCentimeters(sumo::RingNow(State, Rules).radius);
			Show.SetSurroundings(ASumoStage::GetSurroundings(Place, Start));
			const FVector Shown[] = {FVector::ZeroVector, FVector(Start + 90.0, 0.0, 0.0), FVector(0.0, 100.0, 0.0)};
			Show.Update(1.0 / 60.0, State, Shown);
			TestFalse(Name + TEXT(": nobody is down yet"), Show.IsDown(0) || Show.IsDown(1) || Show.IsDown(2));
			State.wrestlers[1].out = 1;
			Show.Update(1.0 / 60.0, State, Shown);
			const double Before = Show.GetPose(1).Location.Size2D();
			State.clock = 100000;
			TestTrue(TEXT("The ring is smaller"), SumoUnits::ToCentimeters(sumo::RingNow(State, Rules).radius) < Start - 10.0);
			Show.Update(1.0 / 60.0, State, Shown);
			TestTrue(Name + TEXT(": the ring doesn't pull whoever fell along"), FMath::Abs(Show.GetPose(1).Location.Size2D() - Before) < 5.0);
			TestTrue(Name + TEXT(": down"), Show.IsDown(1) && !Show.IsDown(0));
			for (int32 Frame = 0; Frame < 120; ++Frame)
			{
				Show.Update(1.0 / 60.0, State, Shown);
			}
			TestFalse(Name + TEXT(": on the bench"), Show.IsDown(1));
		}
		for (const double Speed : {100.0, 700.0, 3000.0})
		{
			FSumoShow Show;
			sumo::ShowTuning Values;
			Values.show = sumo::Fixed::FromInt(1);
			Show.SetTuning(Values, sumo::SimTuning());
			Show.SetSurroundings(Around);
			sumo::SimState State = sumo::StartState();
			State.wrestlers[1].out = 1;
			int32 Landings = 0;
			double Furthest = 0.0;
			for (int32 Frame = 0; Frame < 150; ++Frame)
			{
				const FVector Shown[] = {FVector::ZeroVector, FVector(Whole + 10.0 + Speed * Frame / 60.0, 0.0, 0.0)};
				Show.Update(1.0 / 60.0, State, Shown);
				Furthest = FMath::Max(Furthest, Show.GetPose(1).Location.Size2D());
				for (const FSumoLanding& Landing : Show.TakeLandings())
				{
					++Landings;
					TestTrue(TEXT("Who, where and how fast"), Landing.Player == 1 && Landing.Spot.Z == Around.Floor && Landing.Speed > 100.0);
				}
			}
			const FSumoPose& Pose = Show.GetPose(1);
			TestTrue(Name + TEXT(": with two, whoever is out stays down"), Show.IsDown(1) && !Show.IsDown(0));
			TestEqual(FString::Printf(TEXT("%s at %.0f: comes down once"), *Name, Speed), Landings, 1);
			TestTrue(FString::Printf(TEXT("%s at %.0f: goes no further than %.0f"), *Name, Speed, Furthest), Furthest < Around.Furthest + 40.0);
			if (Around.bLiquid)
			{
				TestTrue(Name + TEXT(": gone"), Pose.Location.Z < Around.Floor - 300.0);
			}
			else
			{
				const double Up = Pose.Rotation.GetUpVector().Z;
				TestTrue(FString::Printf(TEXT("%s: lies there, with the feet at %.0f and leaning %.2f"), *Name, Pose.Location.Z, Up),
					FMath::Abs(Up) < 0.15 && Pose.Location.Z > Around.Floor + 20.0 && Pose.Location.Z < Around.Floor + 100.0);
			}
		}
	}
	return true;
}

#endif
