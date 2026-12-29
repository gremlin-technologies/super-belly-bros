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

	Edge = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Edge"));
	Edge->SetupAttachment(Ring);
	Edge->SetUsingAbsoluteLocation(true);
	Edge->SetUsingAbsoluteScale(true);
	Edge->SetStaticMesh(Cylinder.Object);
	Edge->SetMaterial(0, Material.Object);
	Edge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Edge->SetVisibility(false);

	for (int32 Index = 0; Index < PieceCount; ++Index)
	{
		UStaticMeshComponent* Piece = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Piece%d"), Index));
		Piece->SetupAttachment(Ring);
		Piece->SetUsingAbsoluteLocation(true);
		Piece->SetUsingAbsoluteRotation(true);
		Piece->SetUsingAbsoluteScale(true);
		Piece->SetStaticMesh(Cube.Object);
		Piece->SetMaterial(0, Material.Object);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetVisibility(false);
		Pieces.Add(Piece);
	}

	const sumo::Fixed Whole = sumo::SimTuning().ring_radius;
	SetRadius(Ring, SumoUnits::ToCentimeters(Whole));
	ShowBench(false, Whole);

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

	const auto Paint = [](UStaticMeshComponent* Part, const FLinearColor& Color)
	{
		if (UMaterialInstanceDynamic* Coat = Part->CreateAndSetMaterialInstanceDynamic(0))
		{
			Coat->SetVectorParameterValue(TEXT("Color"), Color);
		}
	};
	const FLinearColor Clay(0.35f, 0.35f, 0.37f);
	const FLinearColor Danger(0.75f, 0.16f, 0.04f);
	Paint(Ring, Clay);
	Paint(Bench, Clay);
	Paint(Edge, Danger);
	for (UStaticMeshComponent* Piece : Pieces)
	{
		Paint(Piece, Danger);
	}
}

void ASumoArena::SetRadius(UStaticMeshComponent* Disc, double Radius)
{
	const double Width = 2.0 * Radius / BasicShapeSize;
	Disc->SetWorldScale3D(FVector(Width, Width, RingHeight / BasicShapeSize));
}

void ASumoArena::ShowRing(const sumo::Ring& Now, double Time)
{
	ShownRadius = SumoUnits::ToCentimeters(Now.radius);
	SetRadius(Ring, SumoUnits::ToCentimeters(Now.warns ? Now.next : Now.radius));
	Edge->SetVisibility(Now.warns);
	if (Now.warns)
	{
		SetRadius(Edge, SumoUnits::ToCentimeters(Now.radius));
		// Never higher than the ring, or it would hide the part that stays.
		Edge->SetRelativeLocation(FVector(1.5 * FMath::Sin(Time * 70.0), 1.5 * FMath::Sin(Time * 91.0),
			-0.5 * RingHeight - 2.0 + 1.0 * FMath::Sin(Time * 57.0)));
	}
}

void ASumoArena::DropEdge(double Inner)
{
	// Drops happen between two pictures, so this is still the ring from before.
	const double Outer = FMath::Max(ShownRadius, Inner);
	const double Wide = Outer - Inner;
	const double Long = 2.0 * UE_DOUBLE_PI * 0.5 * (Outer + Inner) / PieceCount;
	for (int32 Index = 0; Index < PieceCount; ++Index)
	{
		const FRotator Turn(0.0, 360.0 * Index / PieceCount, 0.0);
		UStaticMeshComponent* Piece = Pieces[Index];
		Piece->SetRelativeLocation(Turn.Vector() * 0.5 * (Outer + Inner) + FVector(0.0, 0.0, -0.5 * RingHeight - 4.0));
		Piece->SetRelativeRotation(Turn);
		Piece->SetRelativeScale3D(FVector(Wide, 0.94 * Long, RingHeight) / BasicShapeSize);
		Piece->SetVisibility(true);
		Falling[Index].Speed = Turn.Vector() * FMath::FRandRange(20.0, 90.0);
		Falling[Index].Spin = FRotator(FMath::FRandRange(-160.0, -30.0), 0.0, FMath::FRandRange(-60.0, 60.0));
		Falling[Index].Left = 1.5;
	}
}

void ASumoArena::Update(double Seconds)
{
	constexpr double Gravity = 1600.0;
	for (int32 Index = 0; Index < PieceCount; ++Index)
	{
		FPiece& Piece = Falling[Index];
		if (Piece.Left <= 0.0)
		{
			continue;
		}
		Piece.Left -= Seconds;
		Piece.Speed.Z -= Gravity * Seconds;
		UStaticMeshComponent* Mesh = Pieces[Index];
		Mesh->SetVisibility(Piece.Left > 0.0);
		Mesh->AddWorldOffset(Piece.Speed * Seconds);
		Mesh->AddLocalRotation(Piece.Spin * Seconds);
	}
}

void ASumoArena::ShowBench(bool bShow, sumo::Fixed WholeRing)
{
	Bench->SetVisibility(bShow);
	Bench->SetRelativeLocation(
		FSumoShow::BenchMiddle(SumoUnits::ToCentimeters(WholeRing)) - FVector(0.0, 0.0, 0.5 * BenchSize.Z));
}

void ASumoArena::ShowCamera(const FSumoCameraPose& Pose)
{
	Camera->SetRelativeLocation(Pose.Location);
	Camera->SetRelativeRotation(Pose.Rotation);
	Camera->SetFieldOfView(static_cast<float>(Pose.FieldOfView));
}
