#include "SumoDust.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ASumoDust::ASumoDust()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	for (int32 Index = 0; Index < GrainCount; ++Index)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Grain%d"), Index));
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetStaticMesh(Sphere.Object);
		Mesh->SetMaterial(0, Material.Object);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->SetVisibility(false);
		Meshes.Add(Mesh);
	}
}

void ASumoDust::BeginPlay()
{
	Super::BeginPlay();
	SetColor(FLinearColor(0.75f, 0.62f, 0.42f));
}

void ASumoDust::SetColor(const FLinearColor& Color)
{
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		if (UMaterialInstanceDynamic* Coat = Mesh->CreateAndSetMaterialInstanceDynamic(0))
		{
			Coat->SetVectorParameterValue(TEXT("Color"), Color);
		}
	}
}

void ASumoDust::Puff(const FVector& Spot, double Amount)
{
	const int32 Count = FMath::Clamp(FMath::RoundToInt32(16.0 * Amount), 0, GrainCount);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FGrain& Grain = Grains[NextGrain];
		UStaticMeshComponent* Mesh = Meshes[NextGrain];
		NextGrain = (NextGrain + 1) % GrainCount;

		const FVector Out = FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector();
		Grain.Speed = Out * FMath::FRandRange(150.0, 520.0) + FVector(0.0, 0.0, FMath::FRandRange(120.0, 420.0));
		Grain.Lasts = FMath::FRandRange(0.35f, 0.75f);
		Grain.Left = Grain.Lasts;
		Grain.Size = FMath::FRandRange(0.08f, 0.24f);
		Mesh->SetWorldLocation(Spot + Out * 40.0 + FVector(0.0, 0.0, 10.0));
		Mesh->SetVisibility(true);
	}
}

void ASumoDust::Update(float Seconds)
{
	constexpr double Gravity = 1300.0;
	for (int32 Index = 0; Index < GrainCount; ++Index)
	{
		FGrain& Grain = Grains[Index];
		if (Grain.Left <= 0.0f)
		{
			continue;
		}
		Grain.Left -= Seconds;
		UStaticMeshComponent* Mesh = Meshes[Index];
		if (Grain.Left <= 0.0f)
		{
			Mesh->SetVisibility(false);
			continue;
		}
		Grain.Speed.Z -= Gravity * Seconds;
		Mesh->SetWorldLocation(Mesh->GetComponentLocation() + Grain.Speed * Seconds);
		Mesh->SetWorldScale3D(FVector(Grain.Size * Grain.Left / Grain.Lasts));
	}
}
