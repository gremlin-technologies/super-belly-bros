#include "SumoWrestler.h"

#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SumoActing.h"
#include "SumoAnimInstance.h"
#include "SumoShow.h"
#include "UObject/ConstructorHelpers.h"

#include "sumo/Sim.h"

DEFINE_LOG_CATEGORY_STATIC(LogSumoWrestler, Log, All);

namespace
{
// Art/import makes it from Art/wrestler.
const TCHAR* const MarkPath = TEXT("/Game/Art/SK_Mark.SK_Mark");
constexpr int32 PartCount = static_cast<int32>(ESumoPick::Shoes) + 1;
// In centimeters. The belly reaches 75 in front of the middle, which is belly_radius in
// Tuning/default.json. X is the way a wrestler faces.
constexpr double BodyRadius = 58.0;
constexpr double BodyHeight = 200.0;
constexpr double BellyRadius = 52.0;
constexpr double BasicShapeSize = 100.0;
const FVector BellyMiddle(23.0, 0.0, 88.0);
constexpr int32 PartsInHat = 2;
// Too little to see. Unreal 5.9 keeps last frame's shapes too, and stops the game when a model
// that had none at all gets its first one. So none is ever quite zero.
constexpr float LeastShape = 0.001f;
}

ASumoWrestler::ASumoWrestler()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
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

	const auto AddHat = [this](const TCHAR* Name, UStaticMesh* Mesh, double Height, const FVector& Size)
	{
		Hats.Add(AddPart(Name, Mesh, Material.Object, FVector(0.0, 0.0, Height), Size));
	};
	// P1 has a topknot, P2 a pointed hat, P3 a top hat and P4 a cap with a propeller.
	AddHat(TEXT("KnotBand"), Cylinder.Object, 202.0, FVector(26.0, 26.0, 16.0));
	AddHat(TEXT("Knot"), Sphere.Object, 224.0, FVector(46.0, 46.0, 40.0));
	AddHat(TEXT("Point"), Cone.Object, 236.0, FVector(74.0, 74.0, 96.0));
	AddHat(TEXT("PointBall"), Sphere.Object, 286.0, FVector(22.0));
	AddHat(TEXT("Brim"), Cylinder.Object, 192.0, FVector(126.0, 126.0, 8.0));
	AddHat(TEXT("Crown"), Cylinder.Object, 228.0, FVector(76.0, 76.0, 70.0));
	AddHat(TEXT("Stalk"), Cylinder.Object, 212.0, FVector(10.0, 10.0, 44.0));
	AddHat(TEXT("Propeller"), Cube.Object, 236.0, FVector(20.0, 150.0, 8.0));
	SetPlayer(0);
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

FLinearColor ASumoWrestler::GetPlayerColor(int32 Player)
{
	static const FLinearColor Colors[] = {
		FLinearColor(0.80f, 0.12f, 0.08f),
		FLinearColor(0.05f, 0.25f, 0.80f),
		FLinearColor(0.90f, 0.62f, 0.04f),
		FLinearColor(0.30f, 0.75f, 0.50f),
	};
	static_assert(UE_ARRAY_COUNT(Colors) == sumo::kMostPlayers);
	return Colors[Player];
}

void ASumoWrestler::SetPlayer(int32 Player)
{
	Color = GetPlayerColor(Player);
	for (int32 Index = 0; Index < Hats.Num(); ++Index)
	{
		Hats[Index]->SetVisibility(Index / PartsInHat == Player);
	}
}

void ASumoWrestler::BeginPlay()
{
	Super::BeginPlay();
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
	// The belly comes last. ShowPose counts on that.
	Paints.Add(Paint(Belly, Color));
	for (int32 Index = 0; Index < Eyes.Num(); ++Index)
	{
		Paint(Eyes[Index], FLinearColor::White);
		Paint(Pupils[Index], FLinearColor(0.01f, 0.01f, 0.01f));
	}
	for (UStaticMeshComponent* Part : Hats)
	{
		Paint(Part, FLinearColor(0.85f, 0.85f, 0.80f));
	}
}

USkeletalMeshComponent* ASumoWrestler::AddModel(const TCHAR* Name)
{
	USkeletalMeshComponent* Model = NewObject<USkeletalMeshComponent>(this, Name);
	Model->SetupAttachment(Feet);
	// Unreal's models face along Y, the game's wrestlers along X.
	Model->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Model->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Model->RegisterComponent();
	return Model;
}

bool ASumoWrestler::Wear(const FSumoLook& Look)
{
	// Once for each look, also when a model isn't there.
	if (bTried && Look == Worn)
	{
		return bWorn;
	}
	bTried = true;
	bWorn = false;
	Worn = Look;
	USkeletalMesh* Meshes[PartCount];
	for (int32 Index = 0; Index < PartCount; ++Index)
	{
		const ESumoPick Pick = static_cast<ESumoPick>(Index);
		const FString Path = FSumoLook::ModelPath(Pick, Look.Get(Pick));
		Meshes[Index] = LoadObject<USkeletalMesh>(nullptr, *Path);
		if (!Meshes[Index])
		{
			UE_LOG(LogSumoWrestler, Error, TEXT("Sumo has no model at %s."), *Path);
			return false;
		}
	}
	USkeletalMesh* MarkMesh = LoadObject<USkeletalMesh>(nullptr, MarkPath);
	if (!MarkMesh)
	{
		UE_LOG(LogSumoWrestler, Error, TEXT("Sumo has no model at %s."), MarkPath);
		return false;
	}

	if (Parts.IsEmpty())
	{
		TInlineComponentArray<UStaticMeshComponent*> Capsule(this);
		for (UStaticMeshComponent* Part : Capsule)
		{
			Part->SetVisibility(false);
		}
		Parts = {AddModel(TEXT("HeadModel")), AddModel(TEXT("BodyModel")), AddModel(TEXT("ShoesModel"))};
		Mark = AddModel(TEXT("MarkModel"));
		Mark->SetSkeletalMesh(MarkMesh);
		Mark->SetCastShadow(false);
		// It lies on the floor, whatever the wrestler does.
		Mark->SetUsingAbsoluteLocation(true);
		Mark->SetUsingAbsoluteRotation(true);
		Mark->SetUsingAbsoluteScale(true);
		Dye = UMaterialInstanceDynamic::Create(MarkMesh->GetMaterials()[0].MaterialInterface, this);
		Mark->SetMaterial(0, Dye);
	}
	for (int32 Index = 0; Index < PartCount; ++Index)
	{
		if (Parts[Index]->GetSkeletalMeshAsset() != Meshes[Index])
		{
			Parts[Index]->SetSkeletalMesh(Meshes[Index]);
			Parts[Index]->SetAnimInstanceClass(USumoAnimInstance::StaticClass());
			Parts[Index]->SetMaterial(0, Dye);
			UE_LOG(LogSumoWrestler, Display, TEXT("Sumo model %s"), *Meshes[Index]->GetName());
		}
	}
	Dye->SetVectorParameterValue(TEXT("Player"), Color);
	Dye->SetVectorParameterValue(TEXT("Skin"), Look.GetSkin());
	Dye->SetVectorParameterValue(TEXT("Hair"), Look.GetHair());
	bWorn = true;
	return true;
}

const USkeletalMeshComponent* ASumoWrestler::GetPart(ESumoPick Pick) const
{
	const int32 Index = static_cast<int32>(Pick);
	return Parts.IsValidIndex(Index) ? Parts[Index].Get() : nullptr;
}

void ASumoWrestler::ShowModelPose(const FSumoPose& Pose, const FSumoAct& Act)
{
	for (USkeletalMeshComponent* Part : Parts)
	{
		if (USumoAnimInstance* Animation = Cast<USumoAnimInstance>(Part->GetAnimInstance()))
		{
			Animation->Bones = Act.Bones;
		}
		for (const TPair<FName, float>& Shape : Act.Shapes)
		{
			Part->SetMorphTarget(Shape.Key, FMath::Abs(Shape.Value) < LeastShape ? LeastShape : Shape.Value);
		}
	}
	Dye->SetVectorParameterValue(TEXT("Rainbow"),
		FLinearColor(static_cast<float>(Pose.Hue), 0.55f, 1.0f).HSVToLinearRGB());
	Dye->SetScalarParameterValue(TEXT("RainbowAmount"), 0.75f * static_cast<float>(Pose.Rainbow));
	Dye->SetScalarParameterValue(TEXT("GlowAmount"), 0.7f * static_cast<float>(Pose.Flash));

	// On the floor under them, smaller while they hop, and gone when they fall or stand on the bench.
	const double Air = FMath::Max(Pose.Location.Z, 0.0);
	Mark->SetVisibility(Pose.Location.Z > -5.0 && Air < 45.0);
	Mark->SetWorldLocationAndRotation(FVector(Pose.Location.X, Pose.Location.Y, 0.3), FQuat::Identity);
	const double Wide = Pose.Size * (1.0 + 0.25 * Pose.Mega) * (1.0 - 0.01 * Air);
	Mark->SetWorldScale3D(FVector(Wide, Wide, 1.0));
}

void ASumoWrestler::ShowPose(const FSumoPose& Pose, const FSumoAct& Act)
{
	SetActorTransform(FTransform(Pose.Rotation, Pose.Location, Pose.Scale));
	if (!Parts.IsEmpty())
	{
		ShowModelPose(Pose, Act);
		return;
	}
	Belly->SetRelativeLocation(BellyMiddle + Pose.BellyShift);
	Belly->SetRelativeScale3D(FVector(2.0 * BellyRadius * (Pose.BellySize + 0.2 * Pose.Mega) / BasicShapeSize));
	const float Flash = static_cast<float>(Pose.Flash);
	for (UMaterialInstanceDynamic* Coat : Paints)
	{
		if (Coat)
		{
			Coat->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(Color, FLinearColor::White, Flash));
		}
	}
	if (Paints.Num() > 0 && Paints.Last())
	{
		// The belly alone, so their own color still tells who it is.
		const FLinearColor Bright = FLinearColor(static_cast<float>(Pose.Hue), 0.9f, 1.0f).HSVToLinearRGB();
		const FLinearColor Now = FMath::Lerp(Color, Bright, static_cast<float>(Pose.Rainbow));
		Paints.Last()->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(Now, FLinearColor::White, Flash));
	}
}
