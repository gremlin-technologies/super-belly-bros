#include "SumoArena.h"

#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SumoShow.h"
#include "SumoUnits.h"
#include "UObject/ConstructorHelpers.h"

#include "sumo/Sim.h"

namespace
{
// Unreal works in centimeters. Unreal's basic cylinder is 100 across and 100 tall.
constexpr double RingHeight = 40.0;
const FVector BenchSize(640.0, 130.0, 100.0);
constexpr double BasicShapeSize = 100.0;
}

ASumoArena::ASumoArena()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// The top of the ring is at height 0, where the wrestlers stand.
	Ring = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ring"));
	SetRootComponent(Ring);
	Ring->SetStaticMesh(Cylinder.Object);
	Ring->SetMaterial(0, Material.Object);
	Ring->SetRelativeLocation(FVector(0.0, 0.0, -0.5 * RingHeight));
	Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Bench = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Bench"));
	Bench->SetupAttachment(Ring);
	Bench->SetUsingAbsoluteLocation(true);
	Bench->SetUsingAbsoluteScale(true);
	Bench->SetStaticMesh(Cube.Object);
	Bench->SetMaterial(0, Material.Object);
	Bench->SetRelativeScale3D(BenchSize / BasicShapeSize);
	Bench->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bench->SetVisibility(false);
	SetRingRadius(sumo::SimTuning().ring_radius);

	KeyLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("KeyLight"));
	KeyLight->SetupAttachment(Ring);
	KeyLight->SetUsingAbsoluteScale(true);
	KeyLight->SetRelativeRotation(FRotator(-50.0, -35.0, 0.0));
	KeyLight->SetIntensity(4.0f);
	// Unreal warns when two directional lights rank the same.
	KeyLight->ForwardShadingPriority = 1;

	FillLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("FillLight"));
	FillLight->SetupAttachment(Ring);
	FillLight->SetUsingAbsoluteScale(true);
	FillLight->SetRelativeRotation(FRotator(-30.0, 140.0, 0.0));
	FillLight->SetIntensity(1.2f);
	FillLight->SetCastShadows(false);

	// Looks down the y axis, so the wrestlers' line runs left to right.
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Ring);
	Camera->SetUsingAbsoluteLocation(true);
	Camera->SetUsingAbsoluteRotation(true);
	Camera->SetUsingAbsoluteScale(true);
	ShowCamera(FSumoShow::RestingCamera());
}

void ASumoArena::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	for (UStaticMeshComponent* Part : {Ring.Get(), Bench.Get()})
	{
		if (UMaterialInstanceDynamic* Color = Part->CreateAndSetMaterialInstanceDynamic(0))
		{
			Color->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.35f, 0.35f, 0.37f));
		}
	}
}

void ASumoArena::SetRingRadius(sumo::Fixed Meters)
{
	const double Width = 2.0 * SumoUnits::ToCentimeters(Meters) / BasicShapeSize;
	Ring->SetWorldScale3D(FVector(Width, Width, RingHeight / BasicShapeSize));
	Bench->SetRelativeLocation(
		FSumoShow::BenchMiddle(SumoUnits::ToCentimeters(Meters)) - FVector(0.0, 0.0, 0.5 * BenchSize.Z));
}

void ASumoArena::ShowBench(bool bShow)
{
	Bench->SetVisibility(bShow);
}

void ASumoArena::ShowCamera(const FSumoCameraPose& Pose)
{
	Camera->SetRelativeLocation(Pose.Location);
	Camera->SetRelativeRotation(Pose.Rotation);
	Camera->SetFieldOfView(static_cast<float>(Pose.FieldOfView));
}
