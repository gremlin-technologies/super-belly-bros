#include "Animation/MorphTarget.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "SumoShow.h"
#include "SumoWrestler.h"

#if WITH_DEV_AUTOMATION_TESTS

// The wrestler from Blender arrives the right size and the right way round, with its bones,
// belly shapes and colors, and moves when the game says so.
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
		FMath::Abs(Box.Min.Z) < 2.0 && FMath::IsNearlyEqual(Box.Max.Z, 200.0, 5.0));
	TestTrue(TEXT("Painted by Blender"), Mesh->GetHasVertexColors());
	TestTrue(TEXT("With the game's material"),
		Mesh->GetMaterials().Num() == 1 && Mesh->GetMaterials()[0].MaterialInterface &&
			Mesh->GetMaterials()[0].MaterialInterface->GetName() == TEXT("M_Wrestler"));
	for (const TCHAR* Shape : {TEXT("belly_squash"), TEXT("belly_bulge")})
	{
		TestNotNull(FString::Printf(TEXT("Shape %s"), Shape), Mesh->FindMorphTarget(Shape));
	}
	for (const TCHAR* Bone : {TEXT("root"), TEXT("pelvis"), TEXT("spine"), TEXT("belly"), TEXT("head"),
			TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("thigh_l"), TEXT("foot_l"), TEXT("upperarm_r"), TEXT("foot_r")})
	{
		TestTrue(FString::Printf(TEXT("Bone %s"), Bone), Model->GetBoneIndex(Bone) != INDEX_NONE);
	}

	const auto Show = [&](const FSumoPose& Pose)
	{
		Wrestler->ShowPose(Pose);
		Model->TickAnimation(1.0f / 60.0f, false);
		Model->RefreshBoneTransforms();
	};
	const auto At = [Model](const TCHAR* Bone) { return Model->GetBoneLocation(Bone, EBoneSpaces::WorldSpace); };
	Show(FSumoPose());
	const FVector Belly = At(TEXT("belly"));
	TestTrue(FString::Printf(TEXT("The belly is in front, at %s"), *Belly.ToString()), Belly.Equals(FVector(10.0, 0.0, 82.0), 1.0));
	const FVector Hand = At(TEXT("lowerarm_l"));
	TestTrue(FString::Printf(TEXT("The left arm is on the left, at %s"), *Hand.ToString()), Hand.Equals(FVector(3.0, -66.0, 94.0), 1.0));
	const FVector Size = Model->GetBoneTransform(Model->GetBoneIndex(TEXT("head"))).GetScale3D();
	TestTrue(FString::Printf(TEXT("Nothing is scaled on the way, %s"), *Size.ToString()), Size.Equals(FVector::OneVector, 0.001));

	FSumoPose Pose;
	Pose.BellyShift = FVector(14.0, 0.0, -9.0);
	Pose.BellySize = 1.4;
	Show(Pose);
	const FVector Moved = At(TEXT("belly"));
	TestTrue(FString::Printf(TEXT("The belly goes where it's told, to %s"), *Moved.ToString()), Moved.Equals(FVector(24.0, 0.0, 73.0), 1.0));
	TestTrue(TEXT("The head stays"), At(TEXT("head")).Equals(FVector(0.0, 0.0, 122.0), 1.0));
	TestTrue(TEXT("The belly swells"), Model->GetMorphTarget(TEXT("belly_bulge")) > 0.7f);
	return true;
}

#endif
