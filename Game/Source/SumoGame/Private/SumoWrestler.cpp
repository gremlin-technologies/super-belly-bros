#include "SumoWrestler.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SumoShow.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
// In centimeters. The belly reaches 75 in front of the middle, which is belly_radius in
// Tuning/default.json. X is the way a wrestler faces.
constexpr double BodyRadius = 58.0;
constexpr double BodyHeight = 200.0;
constexpr double BellyRadius = 52.0;
constexpr double BasicShapeSize = 100.0;
const FVector BellyMiddle(23.0, 0.0, 88.0);
}

ASumoWrestler::ASumoWrestler()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	Feet = CreateDefaultSubobject<USceneComponent>(TEXT("Feet"));
	SetRootComponent(Feet);

	const FVector Ball(2.0 * BodyRadius);
	Skin.Add(AddPart(TEXT("Bottom"), Sphere.Object, Material.Object, FVector(0.0, 0.0, BodyRadius), Ball));
	Skin.Add(AddPart(TEXT("Middle"), Cylinder.Object, Material.Object, FVector(0.0, 0.0, 0.5 * BodyHeight),
		FVector(2.0 * BodyRadius, 2.0 * BodyRadius, BodyHeight - 2.0 * BodyRadius)));
	Skin.Add(AddPart(TEXT("Top"), Sphere.Object, Material.Object, FVector(0.0, 0.0, BodyHeight - BodyRadius), Ball));
	Belly = AddPart(TEXT("Belly"), Sphere.Object, Material.Object, BellyMiddle, FVector(2.0 * BellyRadius));

	for (const double Side : {-1.0, 1.0})
	{
		const TCHAR* Which = Side < 0.0 ? TEXT("Left") : TEXT("Right");
		Eyes.Add(AddPart(*FString::Printf(TEXT("%sEye"), Which), Sphere.Object, Material.Object,
			FVector(46.0, 20.0 * Side, 162.0), FVector(26.0)));
		Pupils.Add(AddPart(*FString::Printf(TEXT("%sPupil"), Which), Sphere.Object, Material.Object,
			FVector(56.0, 19.0 * Side, 162.0), FVector(13.0)));
	}
}

UStaticMeshComponent* ASumoWrestler::AddPart(const TCHAR* Name, UStaticMesh* Mesh, UMaterialInterface* Material,
	const FVector& Location, const FVector& Size)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(Feet);
	Part->SetStaticMesh(Mesh);
	Part->SetMaterial(0, Material);
	Part->SetRelativeLocation(Location);
	Part->SetRelativeScale3D(Size / BasicShapeSize);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	return Part;
}

void ASumoWrestler::SetColor(const FLinearColor& InColor)
{
	Color = InColor;
	const auto Paint = [](UStaticMeshComponent* Part, const FLinearColor& PartColor)
	{
		UMaterialInstanceDynamic* Coat = Part->CreateAndSetMaterialInstanceDynamic(0);
		if (Coat)
		{
			Coat->SetVectorParameterValue(TEXT("Color"), PartColor);
		}
		return Coat;
	};
	Paints.Reset();
	for (UStaticMeshComponent* Part : Skin)
	{
		Paints.Add(Paint(Part, Color));
	}
	Paints.Add(Paint(Belly, Color));
	for (int32 Index = 0; Index < Eyes.Num(); ++Index)
	{
		Paint(Eyes[Index], FLinearColor::White);
		Paint(Pupils[Index], FLinearColor(0.01f, 0.01f, 0.01f));
	}
}

void ASumoWrestler::ShowPose(const FSumoPose& Pose)
{
	SetActorTransform(FTransform(Pose.Rotation, Pose.Location, Pose.Scale));
	Belly->SetRelativeLocation(BellyMiddle + Pose.BellyShift);
	Belly->SetRelativeScale3D(FVector(2.0 * BellyRadius * Pose.BellySize / BasicShapeSize));
	const FLinearColor Now = FMath::Lerp(Color, FLinearColor::White, static_cast<float>(Pose.Flash));
	for (UMaterialInstanceDynamic* Coat : Paints)
	{
		if (Coat)
		{
			Coat->SetVectorParameterValue(TEXT("Color"), Now);
		}
	}
}
