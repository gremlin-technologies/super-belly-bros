#include "Animation/MorphTarget.h"
#include "AnimationRuntime.h"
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
#include "SumoWrestler.h"

#if WITH_DEV_AUTOMATION_TESTS

// Every head goes with every body and all shoes: they're the right size and the right way round,
// their joints are in the same places, and they move together when the game says so. Sumo.Models
// checks the rest.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoWrestlerTest, "Sumo.Wrestler",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoWrestlerTest::RunTest(const FString& Parameters)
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

	const FSumoShow Resting;
	const FSumoPose* Poses[] = {&Resting.GetPose(0), &Resting.GetPose(1)};
	FSumoActing Acting;
	Acting.Update(1.0 / 60.0, sumo::StartState(), sumo::SimTuning(), Poses);
	const FSumoAct& Moves = Acting.GetAct(0);
	const TPair<const TCHAR*, FVector> Joints[] = {
		{TEXT("pelvis"), FSumoActing::PelvisStart}, {TEXT("thigh_l"), FSumoActing::HipStart},
		{TEXT("foot_l"), FSumoActing::AnkleStart}, {TEXT("upperarm_l"), FSumoActing::ShoulderStart},
		{TEXT("lowerarm_l"), FSumoActing::ElbowStart}};

	// Wear every part once. The longest list decides how many rounds that takes.
	ASumoWrestler* Wrestler = World->SpawnActor<ASumoWrestler>();
	constexpr ESumoPick Picks[] = {ESumoPick::Head, ESumoPick::Body, ESumoPick::Shoes};
	for (int32 Round = 0; Round < FSumoLook::CountOf(ESumoPick::Head); ++Round)
	{
		const FSumoLook Look = FSumoLook::Starting(Round);
		if (!TestTrue(TEXT("There are models"), Wrestler && Wrestler->Wear(Look)))
		{
			return false;
		}
		TSet<FName> Bones;
		TSet<FName> Shapes;
		for (const ESumoPick Pick : Picks)
		{
			const USkeletalMesh* Mesh = Wrestler->GetPart(Pick)->GetSkeletalMeshAsset();
			const FString Name = Mesh->GetName();
			const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
			for (int32 Bone = 0; Bone < Skeleton.GetNum(); ++Bone)
			{
				Bones.Add(Skeleton.GetBoneName(Bone));
			}
			for (const TObjectPtr<UMorphTarget>& Shape : Mesh->GetMorphTargets())
			{
				Shapes.Add(Shape->GetFName());
			}
			for (const TPair<const TCHAR*, FVector>& Joint : Joints)
			{
				const int32 Bone = Skeleton.FindBoneIndex(Joint.Key);
				if (Bone != INDEX_NONE)
				{
					const FVector Found =
						FAnimationRuntime::GetComponentSpaceTransform(Skeleton, Skeleton.GetRefBonePose(), Bone).GetLocation();
					TestTrue(FString::Printf(TEXT("%s has %s at %s, and the acting says %s"), *Name, Joint.Key, *Found.ToString(),
						*Joint.Value.ToString()), Found.Equals(Joint.Value, 0.1));
				}
			}
			const FBox Box = Mesh->GetImportedBounds().GetBox();
			const FString Size = FString::Printf(TEXT("%s goes from %s to %s"), *Name, *Box.Min.ToString(), *Box.Max.ToString());
			if (Pick == ESumoPick::Head)
			{
				// The nose is in front.
				TestTrue(Size, Box.Max.Z > 185.0 && Box.Max.Z < 235.0 && Box.Min.Z > 95.0 && Box.Max.Y > 22.0);
			}
			else if (Pick == ESumoPick::Body)
			{
				// The belly reaches as far as belly_radius in Tuning/default.json, and the clothes a little further.
				TestTrue(Size, Box.Max.Y > 72.0 && Box.Max.Y < 90.0 && Box.Min.Z > 0.0 && Box.Max.Z < 145.0);
			}
			else
			{
				// They stand on the floor, with the toes in front.
				TestTrue(Size, FMath::Abs(Box.Min.Z) < 1.5 && Box.Max.Z < 48.0 && Box.Max.Y > -Box.Min.Y + 5.0);
			}
		}
		// Everything the acting wants to move is there.
		for (const TPair<FName, FTransform>& Bone : Moves.Bones)
		{
			TestTrue(FString::Printf(TEXT("Look %d has the bone %s"), Round, *Bone.Key.ToString()), Bones.Contains(Bone.Key));
		}
		for (const TPair<FName, float>& Shape : Moves.Shapes)
		{
			TestTrue(FString::Printf(TEXT("Look %d has the shape %s"), Round, *Shape.Key.ToString()), Shapes.Contains(Shape.Key));
		}
	}

	// Whatever head they have, all the damage can be seen on it.
	for (int32 Head = 0; Head < FSumoLook::CountOf(ESumoPick::Head); ++Head)
	{
		FSumoLook Look;
		Look.Change(ESumoPick::Head, Head);
		if (!TestTrue(TEXT("There's a head"), Wrestler->Wear(Look)))
		{
			return false;
		}
		const USkeletalMesh* Mesh = Wrestler->GetPart(ESumoPick::Head)->GetSkeletalMeshAsset();
		const FSkeletalMeshLODRenderData& Data = Mesh->GetResourceForRendering()->LODRenderData[0];
		TMap<int32, int32> Points;
		for (const FSkelMeshRenderSection& Section : Data.RenderSections)
		{
			for (uint32 Point = 0; Point < Section.NumVertices; ++Point)
			{
				++Points.FindOrAdd(Section.BoneMap[Data.GetSkinWeightVertexBuffer()->GetBoneIndex(Section.BaseVertexIndex + Point, 0)]);
			}
		}
		for (const TCHAR* Bone : {TEXT("nose_plaster"), TEXT("cowlick"), TEXT("lump_l"), TEXT("lump_r"), TEXT("black_eye"),
			TEXT("stars"), TEXT("tooth_grit"), TEXT("tooth_worry"), TEXT("tooth_mad")})
		{
			const int32 Found = Points.FindRef(Mesh->GetRefSkeleton().FindBoneIndex(Bone));
			TestTrue(FString::Printf(TEXT("%s has %d points on %s"), *Mesh->GetName(), Found, Bone), Found > 20);
		}
	}

	const auto Show = [&](const FSumoPose& Pose, const FSumoAct& Act)
	{
		Wrestler->ShowPose(Pose, Act);
		for (const ESumoPick Pick : Picks)
		{
			USkeletalMeshComponent* Part = const_cast<USkeletalMeshComponent*>(Wrestler->GetPart(Pick));
			Part->TickAnimation(1.0f / 60.0f, false);
			Part->RefreshBoneTransforms();
		}
	};
	const auto At = [Wrestler](ESumoPick Pick, const TCHAR* Bone)
	{ return Wrestler->GetPart(Pick)->GetBoneLocation(Bone, EBoneSpaces::WorldSpace); };
	Show(FSumoPose(), FSumoAct());
	const FVector Belly = At(ESumoPick::Body, TEXT("belly"));
	TestTrue(FString::Printf(TEXT("The belly is in front, at %s"), *Belly.ToString()), Belly.Equals(FVector(12.0, 0.0, 80.0), 0.5));
	const FVector Arm = At(ESumoPick::Body, TEXT("lowerarm_l"));
	TestTrue(FString::Printf(TEXT("The left arm is on the left, at %s"), *Arm.ToString()), Arm.Equals(FVector(FSumoActing::ElbowStart.Y, -FSumoActing::ElbowStart.X, FSumoActing::ElbowStart.Z), 0.5));
	const USkeletalMeshComponent* HeadPart = Wrestler->GetPart(ESumoPick::Head);
	const FVector Size = HeadPart->GetBoneTransform(HeadPart->GetBoneIndex(TEXT("head"))).GetScale3D();
	TestTrue(FString::Printf(TEXT("Nothing is scaled on the way, %s"), *Size.ToString()), Size.Equals(FVector::OneVector, 0.001));

	const FVector Head = At(ESumoPick::Head, TEXT("head"));
	FSumoAct Act;
	Act.Bones.Add(TEXT("belly"), FTransform(FQuat::Identity, FVector(5.0, 14.0, -9.0)));
	// The left arm straight ahead.
	Act.Bones.Add(TEXT("upperarm_l"), FTransform(FQuat::FindBetweenVectors(
		FSumoActing::ElbowStart - FSumoActing::ShoulderStart, FVector(0.0, 1.0, 0.0))));
	Act.Shapes.Add(TEXT("belly_bulge"), 0.8f);
	Show(FSumoPose(), Act);
	const FVector Moved = At(ESumoPick::Body, TEXT("belly"));
	TestTrue(FString::Printf(TEXT("The belly goes where it's told, to %s"), *Moved.ToString()), Moved.Equals(FVector(26.0, -5.0, 71.0), 0.5));
	const FVector Reached = At(ESumoPick::Body, TEXT("lowerarm_l"));
	const double Length = (FSumoActing::ElbowStart - FSumoActing::ShoulderStart).Size();
	TestTrue(FString::Printf(TEXT("The arm points ahead, with the elbow at %s"), *Reached.ToString()),
		Reached.Equals(FVector(Length - 3.0, -31.0, 113.0), 0.5));
	TestTrue(TEXT("The head stays"), At(ESumoPick::Head, TEXT("head")).Equals(Head, 0.5));
	TestTrue(TEXT("The belly swells"), Wrestler->GetPart(ESumoPick::Body)->GetMorphTarget(TEXT("belly_bulge")) > 0.7f);

	// Unreal 5.9 stops the game when a model gets its first shape after it had none. So every model
	// has all of its shapes switched on all the time, also while they rest.
	FSumoAct Rest;
	for (const TPair<FName, float>& Shape : Moves.Shapes)
	{
		Rest.Shapes.Add(Shape.Key, 0.0f);
	}
	Show(FSumoPose(), Rest);
	for (const ESumoPick Pick : Picks)
	{
		const USkeletalMeshComponent* Part = Wrestler->GetPart(Pick);
		for (const TObjectPtr<UMorphTarget>& Shape : Part->GetSkeletalMeshAsset()->GetMorphTargets())
		{
			const float Amount = Part->GetMorphTarget(Shape->GetFName());
			TestTrue(FString::Printf(TEXT("%s has %s at %f"), *Part->GetSkeletalMeshAsset()->GetName(), *Shape->GetName(), Amount),
				Amount > UE_KINDA_SMALL_NUMBER && Amount < 0.002f);
		}
		TestEqual(FString::Printf(TEXT("%s draws all its shapes"), *Part->GetSkeletalMeshAsset()->GetName()),
			Part->ActiveMorphTargets.Num(), Part->GetSkeletalMeshAsset()->GetMorphTargets().Num());
	}

	// When the hips go up, all three go along.
	FSumoAct Up;
	Up.Bones.Add(TEXT("pelvis"), FTransform(FQuat::Identity, FVector(0.0, 0.0, 10.0)));
	Show(FSumoPose(), Up);
	TestTrue(TEXT("The head goes up with the hips"), At(ESumoPick::Head, TEXT("head")).Equals(Head + FVector(0.0, 0.0, 10.0), 0.5));
	const FVector Thigh = At(ESumoPick::Body, TEXT("thigh_l"));
	TestTrue(TEXT("The shoes and the trousers agree"), Thigh.Equals(At(ESumoPick::Shoes, TEXT("thigh_l")), 0.1));

	TestTrue(TEXT("There's a ring on the floor"), Wrestler->GetMark()->IsVisible());
	FSumoPose Falling;
	Falling.Location.Z = -80.0;
	Show(Falling, FSumoAct());
	TestFalse(TEXT("It doesn't fall with them"), Wrestler->GetMark()->IsVisible());

	FSumoLook Look;
	Look.Change(ESumoPick::Head, -1);
	TestEqual(TEXT("The lists go around"), Look.Get(ESumoPick::Head), FSumoLook::CountOf(ESumoPick::Head) - 1);
	Look.Change(ESumoPick::Head, 1);
	TestEqual(TEXT("And back"), Look.Get(ESumoPick::Head), 0);
	return true;
}

#endif
