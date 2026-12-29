#include "Animation/MorphTarget.h"
#include "Components/SkeletalMeshComponent.h"
#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "SumoActing.h"
#include "SumoLook.h"
#include "SumoShow.h"
#include "SumoUnits.h"
#include "SumoWrestler.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
constexpr double DeepestAllowed = 1.5;

PRAGMA_DISABLE_DEPRECATION_WARNINGS
// How far each point goes for a shape, whichever way this engine hands that out.
template <typename MorphType, typename Visitor>
void VisitShape(const MorphType& Shape, Visitor&& Visit)
{
	if constexpr (requires(int32 Count) { Shape.GetMorphTargetDelta(0, Count)->SourceIdx; })
	{
		int32 Count = 0;
		const auto* Moves = Shape.GetMorphTargetDelta(0, Count);
		for (int32 Index = 0; Moves && Index < Count; ++Index)
		{
			Visit(Moves[Index].SourceIdx, FVector(Moves[Index].PositionDelta));
		}
	}
	else
	{
		for (const auto& Move : const_cast<MorphType&>(Shape).GetMorphLODModels()[0].Vertices)
		{
			Visit(Move.SourceIdx, FVector(Move.PositionDelta));
		}
	}
}
PRAGMA_ENABLE_DEPRECATION_WARNINGS

// One body with everything on it, bent on the processor the way the graphics card does it.
struct FBentBody
{
	const USkeletalMeshComponent* Part = nullptr;
	const FSkeletalMeshLODRenderData* Data = nullptr;
	// The bone of the skeleton for each point and each of its shares.
	TArray<TArray<TPair<int32, double>, TInlineAllocator<4>>> Shares;
	TMap<FName, TArray<TPair<int32, FVector>>> Shapes;
	// Some points of the lower arms and the hands, and the triangles that aren't on an arm.
	TArray<int32> Arms;
	TArray<FIntVector> Body;

	explicit FBentBody(const USkeletalMeshComponent* InPart) : Part(InPart)
	{
		const USkeletalMesh* Mesh = Part->GetSkeletalMeshAsset();
		Data = &Mesh->GetResourceForRendering()->LODRenderData[0];
		const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
		const FSkinWeightVertexBuffer& Weights = *Data->GetSkinWeightVertexBuffer();
		const FPositionVertexBuffer& Points = Data->StaticVertexBuffers.PositionVertexBuffer;
		Shares.SetNum(Points.GetNumVertices());
		TArray<bool> OnBody;
		OnBody.SetNum(Shares.Num());
		TArray<int32> AllArms;
		for (const FSkelMeshRenderSection& Section : Data->RenderSections)
		{
			for (uint32 Point = Section.BaseVertexIndex; Point < Section.BaseVertexIndex + Section.NumVertices; ++Point)
			{
				double Sum = 0.0;
				double Arm = 0.0;
				double Lower = 0.0;
				for (uint32 Index = 0; Index < Weights.GetMaxBoneInfluences(); ++Index)
				{
					const double Weight = Weights.GetBoneWeight(Point, Index);
					if (Weight > 0.0)
					{
						const int32 Bone = Section.BoneMap[Weights.GetBoneIndex(Point, Index)];
						const FString Name = Skeleton.GetBoneName(Bone).ToString();
						Shares[Point].Emplace(Bone, Weight);
						Sum += Weight;
						Arm += Name.Contains(TEXT("arm")) ? Weight : 0.0;
						Lower += Name.StartsWith(TEXT("lowerarm")) ? Weight : 0.0;
					}
				}
				for (TPair<int32, double>& Share : Shares[Point])
				{
					Share.Value /= Sum;
				}
				OnBody[Point] = Arm < 0.03 * Sum;
				if (Lower > 0.97 * Sum)
				{
					AllArms.Add(Point);
				}
			}
		}
		constexpr int32 Samples = 60;
		for (int32 Index = 0; Index < Samples && !AllArms.IsEmpty(); ++Index)
		{
			Arms.Add(AllArms[Index * AllArms.Num() / Samples]);
		}
		TArray<uint32> Corners;
		Data->MultiSizeIndexContainer.GetIndexBuffer(Corners);
		for (int32 Corner = 0; Corner + 2 < Corners.Num(); Corner += 3)
		{
			const FIntVector Triangle(static_cast<int32>(Corners[Corner]), static_cast<int32>(Corners[Corner + 1]), static_cast<int32>(Corners[Corner + 2]));
			if (OnBody[Triangle.X] && OnBody[Triangle.Y] && OnBody[Triangle.Z])
			{
				Body.Add(Triangle);
			}
		}
		for (const TObjectPtr<UMorphTarget>& Shape : Mesh->GetMorphTargets())
		{
			VisitShape(*Shape, [&](uint32 Point, const FVector& Move) { Shapes.FindOrAdd(Shape->GetFName()).Emplace(Point, Move); });
		}
	}

	TArray<FVector> Bend() const
	{
		TArray<FVector> Result;
		Result.SetNum(Shares.Num());
		for (int32 Point = 0; Point < Result.Num(); ++Point)
		{
			Result[Point] = FVector(Data->StaticVertexBuffers.PositionVertexBuffer.VertexPosition(Point));
		}
		for (const TPair<FName, TArray<TPair<int32, FVector>>>& Shape : Shapes)
		{
			const double Amount = Part->GetMorphTarget(Shape.Key);
			for (const TPair<int32, FVector>& Move : Shape.Value)
			{
				Result[Move.Key] += Amount * Move.Value;
			}
		}
		TArray<FMatrix> Bones;
		const TArray<FMatrix44f>& FromRest = Part->GetSkeletalMeshAsset()->GetRefBasesInvMatrix();
		for (int32 Bone = 0; Bone < FromRest.Num(); ++Bone)
		{
			Bones.Add(FMatrix(FromRest[Bone]) * Part->GetBoneTransform(Bone).ToMatrixWithScale());
		}
		for (int32 Point = 0; Point < Result.Num(); ++Point)
		{
			FVector Bent = FVector::ZeroVector;
			for (const TPair<int32, double>& Share : Shares[Point])
			{
				Bent += Share.Value * FVector(Bones[Share.Key].TransformPosition(Result[Point]));
			}
			Result[Point] = Bent;
		}
		return Result;
	}

	// How far forward the body gets, in the world.
	double Front(const TArray<FVector>& Points) const
	{
		double Most = -UE_DOUBLE_BIG_NUMBER;
		for (const FIntVector& Triangle : Body)
		{
			Most = FMath::Max(Most, Points[Triangle.X].X);
		}
		return Most;
	}

	// How deep the arms go into the body, in centimeters.
	double Deepest(const TArray<FVector>& Points) const
	{
		double Most = 0.0;
		for (const int32 Arm : Arms)
		{
			// Seen from the inside, the body is all around.
			const FVector Eye = Points[Arm];
			double Around = 0.0;
			double Nearest = UE_DOUBLE_BIG_NUMBER;
			for (const FIntVector& Triangle : Body)
			{
				const FVector A = Points[Triangle.X] - Eye;
				const FVector B = Points[Triangle.Y] - Eye;
				const FVector C = Points[Triangle.Z] - Eye;
				const double ToA = A.Size();
				const double ToB = B.Size();
				const double ToC = C.Size();
				Around += FMath::Atan2(FVector::DotProduct(A, FVector::CrossProduct(B, C)),
					ToA * ToB * ToC + FVector::DotProduct(A, B) * ToC + FVector::DotProduct(B, C) * ToA + FVector::DotProduct(A, C) * ToB);
				Nearest = FMath::Min(Nearest, ToA);
			}
			if (FMath::Abs(Around) > 0.6 * 2.0 * UE_DOUBLE_PI)
			{
				Most = FMath::Max(Most, Nearest);
			}
		}
		return Most;
	}
};
}

// No arm goes through the body, whatever they wear and whatever they do.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoArmsTest, "Sumo.Arms",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoArmsTest::RunTest(const FString& Parameters)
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

	using EType = sumo::SimEvent::Type;
	struct FMove
	{
		const TCHAR* Name;
		TFunction<void(sumo::Wrestler&)> Set;
		TOptional<EType> Before;
		// Who it happens to: them, or the other one.
		int32 By = 0;
	};
	const auto Runs = [](sumo::Wrestler& Who, int32 X, int32 Y)
	{
		Who.velocity.x = sumo::Fixed::FromInt(X);
		Who.velocity.y = sumo::Fixed::FromInt(Y);
	};
	const FMove Moves[] = {
		{TEXT("Stands"), [](sumo::Wrestler&) {}},
		{TEXT("Runs"), [&](sumo::Wrestler& Who) { Runs(Who, 4, 0); }},
		{TEXT("Winds up"), [](sumo::Wrestler& Who) { Who.charge = 20; }},
		{TEXT("Ready to go"), [](sumo::Wrestler& Who) { Who.charge = 200; }},
		{TEXT("Launches"), [&](sumo::Wrestler& Who) { Who.launch = 5; Runs(Who, 9, 0); }},
		{TEXT("Blocks"), [](sumo::Wrestler& Who) { Who.guard = 5; Who.step = sumo::Wrestler::kBlock; }},
		{TEXT("Steps aside"), [&](sumo::Wrestler& Who) { Who.guard = 5; Who.step = sumo::Wrestler::kStep; Runs(Who, 0, 8); }},
		{TEXT("Gets hit"), [](sumo::Wrestler& Who) { Who.pause = 5; }, EType::kBellyHit, 1},
		{TEXT("Hits"), [](sumo::Wrestler& Who) { Who.pause = 5; }, EType::kBellyHit, 0},
		{TEXT("Flies"), [&](sumo::Wrestler& Who) { Who.recover = 9; Runs(Who, -6, 0); }, EType::kBellyHit, 1},
		{TEXT("Misses"), [](sumo::Wrestler& Who) { Who.recover = 9; }, EType::kMissed, 0},
		{TEXT("Teeters"), [](sumo::Wrestler& Who) { Who.teeter = 20; }},
		{TEXT("Falls"), [](sumo::Wrestler& Who) { Who.out = 1; }},
		{TEXT("Is proud"), [](sumo::Wrestler&) {}, EType::kPerfectBlock, 0},
	};

	ASumoWrestler* Wrestler = World->SpawnActor<ASumoWrestler>();
	for (int32 Clothes = 0; Clothes < FSumoLook::CountOf(ESumoPick::Body); ++Clothes)
	{
		FSumoLook Look;
		Look.Change(ESumoPick::Body, Clothes);
		if (!TestTrue(TEXT("There are models"), Wrestler && Wrestler->Wear(Look)))
		{
			return false;
		}
		USkeletalMeshComponent* Part = const_cast<USkeletalMeshComponent*>(Wrestler->GetPart(ESumoPick::Body));
		const FBentBody Body(Part);
		const FString Name = Part->GetSkeletalMeshAsset()->GetName();
		TestTrue(FString::Printf(TEXT("%s has arms, %d points, and a body, %d triangles"), *Name, Body.Arms.Num(), Body.Body.Num()),
			Body.Arms.Num() == 60 && Body.Body.Num() > 3000);
		TestTrue(FString::Printf(TEXT("%s has shapes that move something"), *Name),
			Body.Shapes.Contains(TEXT("belly_bulge")) && Body.Shapes[TEXT("belly_bulge")].Num() > 500 &&
			Body.Shapes.Contains(TEXT("belly_mega")) && Body.Shapes[TEXT("belly_mega")].Num() > 500);

		const auto Measure = [&](const FSumoPose& Pose, const FSumoAct& Act)
		{
			Wrestler->ShowPose(Pose, Act);
			Part->TickAnimation(1.0f / 60.0f, false);
			Part->RefreshBoneTransforms();
			// In centimeters of their usual size.
			return Body.Deepest(Body.Bend()) / Pose.Size;
		};

		// The test itself has to notice an arm in a belly.
		FSumoAct Wrong;
		Wrong.Bones.Add(TEXT("lowerarm_l"), FTransform(FQuat::FindBetweenVectors(
			FSumoActing::HandStart - FSumoActing::ElbowStart, FVector(-1.0, 0.3, -0.3))));
		const double Found = Measure(FSumoPose(), Wrong);
		TestTrue(FString::Printf(TEXT("%s: an arm %.1f cm deep in the belly gets noticed"), *Name, Found), Found > 5.0);

		for (const bool bMega : {false, true})
		{
			for (const FMove& Move : Moves)
			{
				FSumoShow Show;
				FSumoActing Acting;
				Acting.SetLook(0, Look);
				const FVector Shown[] = {FVector(-200.0, 0.0, 0.0), FVector(200.0, 0.0, 0.0)};
				const FSumoPose* Poses[] = {&Show.GetPose(0), &Show.GetPose(1)};
				sumo::SimState State = sumo::StartState();
				if (Move.Before)
				{
					sumo::SimEvent Event;
					Event.type = *Move.Before;
					Event.player = Move.By;
					Event.other = 1 - Move.By;
					Event.strength = sumo::Fixed::FromInt(1);
					Show.OnEvent(Event, State);
					Acting.OnEvent(Event, State);
				}
				if (bMega)
				{
					State.wrestlers[0].mega = 200;
					State.wrestlers[0].grown = 200;
				}
				Move.Set(State.wrestlers[0]);
				double Most = 0.0;
				for (int32 Frame = 1; Frame <= 40; ++Frame)
				{
					Show.Update(1.0 / 60.0, State, Shown);
					Acting.Update(1.0 / 60.0, State, sumo::SimTuning(), Poses);
					if (Frame % 8 == 0)
					{
						Most = FMath::Max(Most, Measure(*Poses[0], Acting.GetAct(0)));
					}
				}
				TestTrue(FString::Printf(TEXT("%s, %s%s: %.1f cm into the body"), Move.Name, *Name, bMega ? TEXT(" with a mega belly") : TEXT(""), Most), Most < DeepestAllowed);
			}
		}

		// A mega belly is much bigger, and still ends where the match says it does.
		double Fronts[2] = {};
		double Wides[2] = {};
		double Ahead[2] = {};
		for (int32 Mega = 0; Mega < 2; ++Mega)
		{
			FSumoShow Show;
			FSumoActing Acting;
			Acting.SetLook(0, Look);
			const FVector Shown[] = {FVector(-200.0, 0.0, 0.0), FVector(200.0, 0.0, 0.0)};
			const FSumoPose* Poses[] = {&Show.GetPose(0), &Show.GetPose(1)};
			sumo::SimState State = sumo::StartState();
			State.wrestlers[0].mega = 200 * Mega;
			State.wrestlers[0].grown = 200 * Mega;
			for (int32 Frame = 0; Frame < 90; ++Frame)
			{
				Show.Update(1.0 / 60.0, State, Shown);
				Acting.Update(1.0 / 60.0, State, sumo::SimTuning(), Poses);
			}
			Measure(*Poses[0], Acting.GetAct(0));
			const TArray<FVector> Points = Body.Bend();
			Fronts[Mega] = Body.Front(Points) - Shown[0].X;
			for (const FIntVector& Triangle : Body.Body)
			{
				Wides[Mega] = FMath::Max(Wides[Mega], FMath::Abs(Points[Triangle.X].Y));
			}
			const double Reach = SumoUnits::ToCentimeters(sumo::BellyReach(State.wrestlers[0], sumo::SimTuning()));
			TestTrue(FString::Printf(TEXT("%s: the belly ends %.0f cm ahead, and the match says %.0f"), *Name, Fronts[Mega], Reach),
				FMath::Abs(Fronts[Mega] - Reach) < 12.0 + 6.0 * Mega);
			Ahead[Mega] = Fronts[Mega] - Reach;
		}
		// Thick clothes may stick out, and no more than the rest of them grows.
		TestTrue(FString::Printf(TEXT("%s sticks out %.1f cm with a mega belly, and %.1f without"), *Name, Ahead[1], Ahead[0]),
			FMath::Abs(Ahead[1] - 1.3 * Ahead[0]) < 5.0);
		TestTrue(FString::Printf(TEXT("%s: a mega belly is %.0f cm to the side, and was %.0f"), *Name, Wides[1], Wides[0]),
			Wides[1] > 1.5 * Wides[0]);

		for (const bool bMega : {false, true})
		{
			for (int32 Dance = 0; Dance < static_cast<int32>(ESumoDance::Count); ++Dance)
			{
				FSumoLook Dancer = Look;
				Dancer.Change(ESumoPick::Dance, Dance);
				FSumoActing Acting;
				Acting.SetLook(0, Dancer);
				FSumoPose Pose;
				Pose.Mega = bMega ? 1.0 : 0.0;
				Pose.Size = bMega ? 1.3 : 1.0;
				Pose.Scale *= Pose.Size;
				const FSumoPose* Poses[] = {&Pose};
				const bool Dancing[] = {true};
				double Most = 0.0;
				for (int32 Frame = 1; Frame <= 60; ++Frame)
				{
					Acting.Dress(1.0 / 60.0, Poses, Dancing);
					if (Frame > 20 && Frame % 5 == 0)
					{
						Most = FMath::Max(Most, Measure(Pose, Acting.GetAct(0)));
					}
				}
				TestTrue(FString::Printf(TEXT("%s dances %d%s: %.1f cm into the body"), *Name, Dance, bMega ? TEXT(" with a mega belly") : TEXT(""), Most), Most < DeepestAllowed);
			}
		}
	}
	return true;
}

#endif
