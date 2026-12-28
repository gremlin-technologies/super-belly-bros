#include "SumoWrestler.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
// In centimeters. Only for show until the core knows how big a wrestler is.
constexpr double BodyRadius = 75.0;
constexpr double BodyHeight = 200.0;
constexpr double BasicShapeSize = 100.0;
}

ASumoWrestler::ASumoWrestler()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// The actor's own spot is between the feet, on the floor.
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Feet")));

	const double Width = 2.0 * BodyRadius / BasicShapeSize;
	const double Straight = BodyHeight - 2.0 * BodyRadius;
	const auto AddPart = [this](const TCHAR* Name, UStaticMesh* Mesh, UMaterialInterface* PartMaterial, double Height,
		const FVector& Scale)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(RootComponent);
		Part->SetStaticMesh(Mesh);
		Part->SetMaterial(0, PartMaterial);
		Part->SetRelativeLocation(FVector(0.0, 0.0, Height));
		Part->SetRelativeScale3D(Scale);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Parts.Add(Part);
	};
	AddPart(TEXT("Bottom"), Sphere.Object, Material.Object, BodyRadius, FVector(Width));
	AddPart(TEXT("Middle"), Cylinder.Object, Material.Object, 0.5 * BodyHeight,
		FVector(Width, Width, Straight / BasicShapeSize));
	AddPart(TEXT("Top"), Sphere.Object, Material.Object, BodyHeight - BodyRadius, FVector(Width));
}

void ASumoWrestler::SetColor(const FLinearColor& Color)
{
	for (UStaticMeshComponent* Part : Parts)
	{
		if (UMaterialInstanceDynamic* Paint = Part->CreateAndSetMaterialInstanceDynamic(0))
		{
			Paint->SetVectorParameterValue(TEXT("Color"), Color);
		}
	}
}
