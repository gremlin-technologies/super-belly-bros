#include "Animation/MorphTarget.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "StaticMeshResources.h"
#include "SumoActing.h"
#include "SumoShow.h"
#include "SumoWrestler.h"

#if WITH_DEV_AUTOMATION_TESTS

// The wrestler from Blender arrives the right size and the right way round, with its bones,
// shapes and colors, and moves when the game says so.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoModelTest, "Sumo.Model",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoModelTest::RunTest(const FString& Parameters)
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

	ASumoWrestler* Wrestler = World->SpawnActor<ASumoWrestler>();
	if (!TestTrue(TEXT("There's a model"), Wrestler && Wrestler->UseModel()))
	{
		return false;
	}
	USkeletalMeshComponent* Model = const_cast<USkeletalMeshComponent*>(Wrestler->GetModel());
	const USkeletalMesh* Mesh = Model->GetSkeletalMeshAsset();
	const FBox Box = Mesh->GetImportedBounds().GetBox();
	TestTrue(FString::Printf(TEXT("It stands on the floor, %.1f to %.1f"), Box.Min.Z, Box.Max.Z),
		FMath::Abs(Box.Min.Z) < 3.0 && Box.Max.Z > 185.0 && Box.Max.Z < 225.0);
	TestTrue(TEXT("With the game's material"),
		Mesh->GetMaterials().Num() == 1 && Mesh->GetMaterials()[0].MaterialInterface &&
			Mesh->GetMaterials()[0].MaterialInterface->GetName() == TEXT("M_Wrestler"));

	// Everything the acting wants to move is there, and starts where the acting thinks it does.
	const FSumoShow Resting;
	const FSumoPose* Poses[] = {&Resting.GetPose(0), &Resting.GetPose(1)};
	FSumoActing Acting;
	Acting.Update(1.0 / 60.0, sumo::StartState(), sumo::SimTuning(), Poses);
	for (const TPair<FName, FTransform>& Bone : Acting.GetAct(0).Bones)
	{
		TestTrue(FString::Printf(TEXT("Bone %s"), *Bone.Key.ToString()), Model->GetBoneIndex(Bone.Key) != INDEX_NONE);
	}
	for (const TPair<FName, float>& Shape : Acting.GetAct(0).Shapes)
	{
		TestNotNull(FString::Printf(TEXT("Shape %s"), *Shape.Key.ToString()), Mesh->FindMorphTarget(Shape.Key));
	}
	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
	const TPair<const TCHAR*, FVector> Starts[] = {
		{TEXT("pelvis"), FSumoActing::PelvisStart}, {TEXT("thigh_l"), FSumoActing::HipStart},
		{TEXT("foot_l"), FSumoActing::AnkleStart}, {TEXT("upperarm_l"), FSumoActing::ShoulderStart},
		{TEXT("lowerarm_l"), FSumoActing::ElbowStart}};
	for (const TPair<const TCHAR*, FVector>& Start : Starts)
	{
		const FVector Found = FAnimationRuntime::GetComponentSpaceTransform(
			Skeleton, Skeleton.GetRefBonePose(), Skeleton.FindBoneIndex(Start.Key)).GetLocation();
		TestTrue(FString::Printf(TEXT("%s starts at %s, and the acting says %s"), Start.Key, *Found.ToString(),
			*Start.Value.ToString()), Found.Equals(Start.Value, 0.1));
	}

	// The colors come as texture coordinates. make_dumpling.py says which is which.
	const FStaticMeshVertexBuffer& Points =
		Mesh->GetResourceForRendering()->LODRenderData[0].StaticVertexBuffers.StaticMeshVertexBuffer;
	if (TestEqual(TEXT("Three pairs of numbers for each point"), static_cast<int32>(Points.GetNumTexCoords()), 3))
	{
		int32 Belt = 0;
		int32 Dough = 0;
		int32 Cream = 0;
		const int32 Count = static_cast<int32>(Points.GetNumVertices());
		for (int32 Point = 0; Point < Count; ++Point)
		{
			const FVector2f Look = Points.GetVertexUV(Point, 0);
			const FVector2f RedGreen = Points.GetVertexUV(Point, 1);
			const FVector2f Blue = Points.GetVertexUV(Point, 2);
			Belt += Look.Y > 0.9f;
			Dough += Blue.Y > 0.9f;
			Cream += RedGreen.X > 0.9f && RedGreen.Y > 0.7f && Blue.X > 0.5f;
		}
		TestTrue(FString::Printf(TEXT("%d of %d points have the player's color"), Belt, Count),
			Belt > Count / 50 && Belt < Count / 2);
		TestTrue(FString::Printf(TEXT("%d are dough, %d of all are cream"), Dough, Cream),
			Dough > Count / 5 && Cream > Dough / 2);
	}

	// Unreal only draws the front of a triangle, and which side that is comes from the order of its
	// corners. Inside out, a belly is a hole. A ball of Unreal's own shows the right order.
	const auto Facing = [](const FStaticMeshVertexBuffers& Buffers, const TArray<uint32>& Corners)
	{
		int32 Along = 0;
		for (int32 Index = 0; Index + 2 < Corners.Num(); Index += 3)
		{
			const FVector3f A = Buffers.PositionVertexBuffer.VertexPosition(Corners[Index]);
			const FVector3f B = Buffers.PositionVertexBuffer.VertexPosition(Corners[Index + 1]);
			const FVector3f C = Buffers.PositionVertexBuffer.VertexPosition(Corners[Index + 2]);
			const FVector4f Normal = Buffers.StaticMeshVertexBuffer.VertexTangentZ(Corners[Index]);
			Along += FVector3f::DotProduct(FVector3f::CrossProduct(B - A, C - A), FVector3f(Normal)) > 0.0f;
		}
		return 3.0 * Along / FMath::Max(Corners.Num(), 1);
	};
	TArray<uint32> Corners;
	const UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	const FStaticMeshLODResources& BallData = Ball->GetRenderData()->LODResources[0];
	BallData.IndexBuffer.GetCopy(Corners);
	const double Right = Facing(BallData.VertexBuffers, Corners);
	const FSkeletalMeshLODRenderData& ModelData = Mesh->GetResourceForRendering()->LODRenderData[0];
	ModelData.MultiSizeIndexContainer.GetIndexBuffer(Corners);
	const double Ours = Facing(ModelData.StaticVertexBuffers, Corners);
	TestTrue(FString::Printf(TEXT("No triangle is inside out: %.3f, and a ball has %.3f"), Ours, Right),
		(Right < 0.01 && Ours < 0.05) || (Right > 0.99 && Ours > 0.95));

	const auto Show = [&](const FSumoPose& Pose, const FSumoAct& Act)
	{
		Wrestler->ShowPose(Pose, Act);
		Model->TickAnimation(1.0f / 60.0f, false);
		Model->RefreshBoneTransforms();
	};
	const auto At = [Model](const TCHAR* Bone) { return Model->GetBoneLocation(Bone, EBoneSpaces::WorldSpace); };
	Show(FSumoPose(), FSumoAct());
	const FVector Belly = At(TEXT("belly"));
	TestTrue(FString::Printf(TEXT("The belly is in front, at %s"), *Belly.ToString()), Belly.Equals(FVector(12.0, 0.0, 80.0), 0.5));
	const FVector Arm = At(TEXT("lowerarm_l"));
	TestTrue(FString::Printf(TEXT("The left arm is on the left, at %s"), *Arm.ToString()), Arm.Equals(FVector(4.0, -63.0, 101.0), 0.5));
	const FVector Size = Model->GetBoneTransform(Model->GetBoneIndex(TEXT("head"))).GetScale3D();
	TestTrue(FString::Printf(TEXT("Nothing is scaled on the way, %s"), *Size.ToString()), Size.Equals(FVector::OneVector, 0.001));

	const FVector Head = At(TEXT("head"));
	FSumoAct Act;
	Act.Bones.Add(TEXT("belly"), FTransform(FQuat::Identity, FVector(5.0, 14.0, -9.0)));
	// The left arm straight ahead.
	Act.Bones.Add(TEXT("upperarm_l"), FTransform(FQuat::FindBetweenVectors(
		FSumoActing::ElbowStart - FSumoActing::ShoulderStart, FVector(0.0, 1.0, 0.0))));
	Act.Shapes.Add(TEXT("belly_bulge"), 0.8f);
	Show(FSumoPose(), Act);
	const FVector Moved = At(TEXT("belly"));
	TestTrue(FString::Printf(TEXT("The belly goes where it's told, to %s"), *Moved.ToString()), Moved.Equals(FVector(26.0, -5.0, 71.0), 0.5));
	const FVector Reached = At(TEXT("lowerarm_l"));
	const double Length = (FSumoActing::ElbowStart - FSumoActing::ShoulderStart).Size();
	TestTrue(FString::Printf(TEXT("The arm points ahead, with the elbow at %s"), *Reached.ToString()),
		Reached.Equals(FVector(2.0 + Length, -42.0, 110.0), 0.5));
	TestTrue(TEXT("The head stays"), At(TEXT("head")).Equals(Head, 0.5));
	TestTrue(TEXT("The belly swells"), Model->GetMorphTarget(TEXT("belly_bulge")) > 0.7f);
	return true;
}

#endif
