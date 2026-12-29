#include "Components/SkeletalMeshComponent.h"
#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "StaticMeshResources.h"
#include "SumoShow.h"
#include "SumoWords.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
// Which side of a triangle is its front comes from the order of its corners. This is the share of
// them that go the same way around as their normals say.
double ShareAlong(const FStaticMeshVertexBuffers& Buffers, const TArray<uint32>& Corners)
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
}
}

// Everything from Art/ arrives whole: with a material and its colors, and right side out.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoModelsTest, "Sumo.Models",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoModelsTest::RunTest(const FString& Parameters)
{
	TArray<uint32> Corners;
	// A ball of Unreal's own shows which way around is the front.
	const UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	const FStaticMeshLODResources& BallData = Ball->GetRenderData()->LODResources[0];
	BallData.IndexBuffer.GetCopy(Corners);
	const double Right = ShareAlong(BallData.VertexBuffers, Corners);
	TestTrue(FString::Printf(TEXT("All of a ball goes one way, %.3f"), Right), Right < 0.01 || Right > 0.99);

	TArray<UObject*> Assets;
	EngineUtils::FindOrLoadAssetsByPath(TEXT("/Game/Art"), Assets, EngineUtils::ATL_Regular);
	int32 Count = 0;
	for (const UObject* Asset : Assets)
	{
		const USkeletalMesh* Mesh = Cast<USkeletalMesh>(Asset);
		if (!Mesh)
		{
			continue;
		}
		++Count;
		const FString Name = Mesh->GetName();
		const TArray<FSkeletalMaterial>& Materials = Mesh->GetMaterials();
		TestTrue(Name + TEXT(" has a material of the game"), Materials.Num() == 1 && Materials[0].MaterialInterface &&
			Materials[0].MaterialInterface->GetPathName().StartsWith(TEXT("/Game/Art/")));

		// The colors come as texture coordinates. make_models.py says which is which.
		const FSkeletalMeshLODRenderData& Data = Mesh->GetResourceForRendering()->LODRenderData[0];
		const FStaticMeshVertexBuffer& Points = Data.StaticVertexBuffers.StaticMeshVertexBuffer;
		if (TestTrue(Name + TEXT(" has its colors"), Points.GetNumTexCoords() == 4))
		{
			// Lost on the way, all of them would be 0. A little over 1 is a light shade of hair.
			FBox2f Numbers(ForceInit);
			for (uint32 Point = 0; Point < Points.GetNumVertices(); ++Point)
			{
				for (uint32 Pair = 0; Pair < Points.GetNumTexCoords(); ++Pair)
				{
					Numbers += FVector2f(Points.GetVertexUV(Point, Pair));
				}
			}
			TestTrue(FString::Printf(TEXT("%s has real colors, %s"), *Name, *Numbers.ToString()),
				Numbers.Min.GetMin() > -0.01f && Numbers.Max.GetMax() < 1.25f && Numbers.Max.GetMax() > 0.3f);
		}

		Data.MultiSizeIndexContainer.GetIndexBuffer(Corners);
		const double Ours = ShareAlong(Data.StaticVertexBuffers, Corners);
		TestTrue(FString::Printf(TEXT("%s is right side out: %.3f, and a ball has %.3f"), *Name, Ours, Right),
			FMath::Abs(Ours - Right) < 0.05);
	}
	TestTrue(FString::Printf(TEXT("There are models, %d"), Count), Count >= static_cast<int32>(ASumoWords::EWord::Count));
	return true;
}

// The right word for a hit, facing the camera, and then gone.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSumoWordsTest, "Sumo.Words",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSumoWordsTest::RunTest(const FString& Parameters)
{
	using EWord = ASumoWords::EWord;
	using EType = sumo::SimEvent::Type;
	const TPair<double, EWord> Hits[] = {{0.05, EWord::Count}, {0.2, EWord::Boop}, {0.4, EWord::Bop}, {0.6, EWord::Bam},
		{0.8, EWord::Whap}, {1.0, EWord::Wham}, {5.0, EWord::Wham}};
	for (const TPair<double, EWord>& Hit : Hits)
	{
		TestTrue(FString::Printf(TEXT("The word for %.2f"), Hit.Key), ASumoWords::ForHit(Hit.Key) == Hit.Value);
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};
	ASumoWords* Words = World->SpawnActor<ASumoWords>();
	if (!TestTrue(TEXT("There are words"), Words && Words->LoadModels()))
	{
		return false;
	}
	const FSumoCameraPose Camera = FSumoShow::RestingCamera();
	const auto Shows = [Words](EWord Word) { return Words->GetShown(Word) != nullptr; };
	const auto Happens = [Words](EType Type, int32 Percent)
	{
		sumo::SimEvent Event;
		Event.type = Type;
		Event.strength = sumo::Fixed::FromRatio(Percent, 100);
		Event.direction.x = sumo::Fixed::FromRatio(1, 1);
		Words->OnEvent(Event);
	};
	constexpr double Frame = 1.0 / 60.0;

	Words->Update(Frame, Camera);
	TestFalse(TEXT("Nothing happened yet"), Shows(EWord::Wham));
	Happens(EType::kBellyHit, 100);
	Words->Update(0.2, Camera);
	if (const USkeletalMeshComponent* Wham = Words->GetShown(EWord::Wham); TestNotNull(TEXT("WHAM"), Wham))
	{
		// The model faces along Y, with its left, where a word goes on, at X.
		const FTransform Where = Wham->GetComponentTransform();
		const FVector Ahead = Camera.Rotation.Vector();
		const FVector RightHand = FRotationMatrix(Camera.Rotation).GetUnitAxis(EAxis::Y);
		TestTrue(TEXT("It faces the camera"), (Where.GetUnitAxis(EAxis::Y) | Ahead) < -0.99);
		TestTrue(TEXT("It reads from left to right"), (Where.GetUnitAxis(EAxis::X) | RightHand) > 0.98);
		TestTrue(TEXT("It's upright"), Where.GetUnitAxis(EAxis::Z).Z > 0.3);
	}
	Words->Update(1.0, Camera);
	TestFalse(TEXT("It doesn't stay"), Shows(EWord::Wham));

	Happens(EType::kPerfectBlock, 100);
	Happens(EType::kBellyHit, 100);
	Words->Update(Frame, Camera);
	TestTrue(TEXT("A block says BONK"), Shows(EWord::Bonk) && !Shows(EWord::Wham));
	Happens(EType::kBellyHit, 60);
	Words->Update(Frame, Camera);
	TestTrue(TEXT("And the hit after it has its own word"), Shows(EWord::Bam));

	Happens(EType::kRingOut, 100);
	Words->Update(Frame, Camera);
	TestFalse(TEXT("They have to fall first"), Shows(EWord::Kerplunk));
	Words->Update(0.4, Camera);
	TestTrue(TEXT("KERPLUNK"), Shows(EWord::Kerplunk));
	return true;
}

#endif
