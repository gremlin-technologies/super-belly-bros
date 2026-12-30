#include "SumoStage.h"

#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SumoAnimInstance.h"
#include "SumoShow.h"

DEFINE_LOG_CATEGORY_STATIC(LogSumoStage, Log, All);

namespace
{
// The ring everything around it was made for.
constexpr double UsualRing = 455.0;

// Art/arena/floor.py has these too. A floor is built this wide, and its shape `wide` moves the edge
// out by this much more. What's drawn on it hangs on bones, one for each band around the middle.
constexpr double HomeRadius = 60.0;
constexpr double WideReach = 900.0;
constexpr double BandWidth = 90.0;
constexpr int32 BandCount = 7;
// What's drawn on the floor stays this far from the edge.
constexpr double BandMargin = 30.0;

// Art/arena/milk.py has these too.
constexpr double MilkSurface = -90.0;
constexpr double GlassRadius = 800.0;
constexpr int32 FanCount = 6;
// Art/arena/hall.py has these too: the floor, and the first row of people.
constexpr double HallGround = -140.0;
constexpr double FirstRow = 850.0;
constexpr int32 CrowdCount = 8;

// In seconds.
constexpr double SplashLasts = 1.1;
constexpr double DropGravity = 1500.0;

// "band" and 3 are band_3. An FName keeps that number on its own, so this makes no text.
FName BoneOf(const TCHAR* Kind, int32 Index)
{
	return FName(Kind, NAME_EXTERNAL_TO_INTERNAL(Index));
}

// So small that it's gone, and under the floor.
FTransform TuckedAway(double Below)
{
	return FTransform(FQuat::Identity, FVector(0.0, 0.0, -Below), FVector(0.001));
}
}

ASumoStage::ASumoStage()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

USkeletalMesh* ASumoStage::Load(const TCHAR* Part)
{
	// Art/import makes them from Art/arena.
	const FString Name = FString::Printf(TEXT("SK_%s_%s"), *SumoPlace::IdOf(Place), Part);
	const FString Path = FString::Printf(TEXT("/Game/Art/%s.%s"), *Name, *Name);
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *Path);
	if (Mesh)
	{
		UE_LOG(LogSumoStage, Display, TEXT("Sumo model %s"), *Mesh->GetName());
	}
	else
	{
		UE_LOG(LogSumoStage, Error, TEXT("Sumo has no model at %s."), *Path);
	}
	return Mesh;
}

USkeletalMeshComponent* ASumoStage::AddModel(const FString& Name, USkeletalMesh* Mesh, bool bMoves)
{
	USkeletalMeshComponent* Model = NewObject<USkeletalMeshComponent>(this, *Name);
	Model->SetupAttachment(RootComponent);
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Model->SetSkeletalMesh(Mesh);
	if (bMoves)
	{
		Model->SetAnimInstanceClass(USumoAnimInstance::StaticClass());
		Model->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	}
	Model->RegisterComponent();
	return Model;
}

bool ASumoStage::LoadModels(ESumoPlace InPlace)
{
	Place = InPlace;
	const bool bCookie = Place == ESumoPlace::Cookie;
	USkeletalMesh* FloorMesh = Load(TEXT("Floor"));
	USkeletalMesh* AroundMesh = Load(TEXT("Place"));
	USkeletalMesh* BenchMesh = Load(TEXT("Bench"));
	USkeletalMesh* PieceMesh = Load(TEXT("Piece"));
	USkeletalMesh* GlassMesh = bCookie ? Load(TEXT("Glass")) : nullptr;
	USkeletalMesh* SplashMesh = bCookie ? Load(TEXT("Splash")) : nullptr;
	if (!FloorMesh || !AroundMesh || !BenchMesh || !PieceMesh || (bCookie && (!GlassMesh || !SplashMesh)))
	{
		return false;
	}

	Floor = AddModel(TEXT("Floor"), FloorMesh, true);
	Edge = AddModel(TEXT("Edge"), FloorMesh, true);
	EdgeDye = UMaterialInstanceDynamic::Create(FloorMesh->GetMaterials()[0].MaterialInterface, this);
	EdgeDye->SetVectorParameterValue(TEXT("Glow"), FLinearColor(0.8f, 0.05f, 0.02f));
	Edge->SetMaterial(0, EdgeDye);
	Edge->SetVisibility(false);
	for (USkeletalMeshComponent* Model : {Floor.Get(), Edge.Get()})
	{
		// Unreal goes by the size it was built with, and `wide` makes it much bigger.
		Model->SetBoundsScale(static_cast<float>((HomeRadius + WideReach) / HomeRadius));
	}
	Around = AddModel(TEXT("Around"), AroundMesh, true);
	Bench = AddModel(TEXT("Bench"), BenchMesh, false);
	Bench->SetVisibility(false);
	for (int32 Index = 0; Index < PieceCount; ++Index)
	{
		USkeletalMeshComponent* Piece = AddModel(FString::Printf(TEXT("Piece%d"), Index), PieceMesh, false);
		Piece->SetVisibility(false);
		Pieces.Add(Piece);
	}
	if (bCookie)
	{
		Glass = AddModel(TEXT("Glass"), GlassMesh, false);
		Glass->SetCastShadow(false);
		for (int32 Index = 0; Index < SplashCount; ++Index)
		{
			USkeletalMeshComponent* Model = AddModel(FString::Printf(TEXT("Splash%d"), Index), SplashMesh, true);
			// The drops fly far from where they were built.
			Model->SetBoundsScale(4.0f);
			Model->SetVisibility(false);
			SplashModels.Add(Model);
		}
	}
	FitAround(UsualRing);
	ShowFloor(UsualRing, false, UsualRing, 0.0);
	return true;
}

void ASumoStage::SetShown(bool bShow)
{
	SetActorHiddenInGame(!bShow);
}

void ASumoStage::SetFloorRadius(USkeletalMeshComponent* Model, double Radius)
{
	Model->SetMorphTarget(TEXT("wide"), static_cast<float>(FMath::Max(Radius - HomeRadius, 0.0) / WideReach));
	if (USumoAnimInstance* Animation = Cast<USumoAnimInstance>(Model->GetAnimInstance()))
	{
		for (int32 Band = 0; Band < BandCount; ++Band)
		{
			const bool bFits = BandWidth * (Band + 1) <= Radius - BandMargin;
			Animation->Bones.Add(BoneOf(TEXT("band"), Band), bFits ? FTransform::Identity : TuckedAway(9.0));
		}
	}
}

void ASumoStage::ShowFloor(double Radius, bool bWarns, double WarningRadius, double Time)
{
	SetFloorRadius(Floor, Radius);
	Edge->SetVisibility(bWarns);
	if (bWarns)
	{
		SetFloorRadius(Edge, WarningRadius);
		// Never higher than the floor, or it would hide the part that stays.
		Edge->SetRelativeLocation(FVector(1.5 * FMath::Sin(Time * 70.0), 1.5 * FMath::Sin(Time * 91.0),
			-2.0 + 1.0 * FMath::Sin(Time * 57.0)));
		EdgeDye->SetScalarParameterValue(TEXT("GlowAmount"), static_cast<float>(0.5 + 0.15 * FMath::Sin(Time * 16.0)));
	}
}

double ASumoStage::GrownFor(double WholeRing)
{
	// FSumoShow::RestingCamera backs off by the same.
	return FMath::Max(WholeRing / UsualRing, 1.0);
}

void ASumoStage::FitAround(double WholeRing)
{
	const double Grown = GrownFor(WholeRing);
	// The milk and the floor of the hall stay as high as they are, since wrestlers stay as big as they are.
	const double Level = Place == ESumoPlace::Cookie ? MilkSurface : HallGround;
	const FTransform Fit(FQuat::Identity, FVector(0.0, 0.0, Level * (1.0 - Grown)), FVector(Grown));
	Around->SetRelativeTransform(Fit);
	if (Glass)
	{
		Glass->SetRelativeTransform(Fit);
	}
}

void ASumoStage::ShowBench(bool bShow, const FVector& MiddleOfTop)
{
	Bench->SetVisibility(bShow);
	Bench->SetRelativeLocation(MiddleOfTop);
}

double ASumoStage::GetPieceHeight() const
{
	return Place == ESumoPlace::Cookie ? 80.0 : 60.0;
}

FSumoSurroundings ASumoStage::GetSurroundings(ESumoPlace Which, double WholeRing)
{
	const double Grown = GrownFor(WholeRing);
	FSumoSurroundings Result;
	if (Which == ESumoPlace::Cookie)
	{
		// Inside of the glass, so everyone makes a splash.
		Result.Floor = MilkSurface;
		Result.bLiquid = true;
		Result.Furthest = (GlassRadius - 65.0) * Grown;
	}
	else
	{
		// On the mat, in front of the first row.
		Result.Floor = HallGround;
		Result.bLiquid = false;
		Result.Furthest = (FirstRow - 110.0) * Grown;
	}
	return Result;
}

FLinearColor ASumoStage::GetDustColor(ESumoPlace Which)
{
	return Which == ESumoPlace::Cookie ? FLinearColor(0.11f, 0.055f, 0.035f) : FLinearColor(0.75f, 0.62f, 0.42f);
}

void ASumoStage::Splash(const FVector& Spot, double Speed)
{
	if (SplashModels.IsEmpty())
	{
		return;
	}
	FSplash& Now = Splashes[NextSplash];
	USkeletalMeshComponent* Model = SplashModels[NextSplash];
	NextSplash = (NextSplash + 1) % SplashCount;
	Now.Age = 0.0;
	Now.Size = FMath::GetMappedRangeValueClamped(FVector2D(300.0, 1200.0), FVector2D(0.8, 1.35), Speed);
	for (FVector& Drop : Now.DropSpeeds)
	{
		Drop = FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector() * FMath::FRandRange(60.0, 330.0) +
			FVector(0.0, 0.0, FMath::FRandRange(420.0, 820.0));
	}
	Model->SetRelativeLocation(FVector(Spot.X, Spot.Y, MilkSurface));
	Model->SetRelativeScale3D(FVector(Now.Size));
}

void ASumoStage::UpdateSplashes(double Seconds)
{
	for (int32 Index = 0; Index < SplashModels.Num(); ++Index)
	{
		FSplash& Now = Splashes[Index];
		USkeletalMeshComponent* Model = SplashModels[Index];
		if (Now.Age >= 0.0)
		{
			Now.Age += Seconds;
			Now.Age = Now.Age < SplashLasts ? Now.Age : -1.0;
		}
		Model->SetVisibility(Now.Age >= 0.0);
		USumoAnimInstance* Animation = Cast<USumoAnimInstance>(Model->GetAnimInstance());
		if (Now.Age < 0.0 || !Animation)
		{
			continue;
		}
		// The crown shoots up and sinks back into the milk, which hides whatever is under it.
		const double Up = FMath::Clamp(Now.Age / 0.14, 0.0, 1.0);
		const double Sinks = FMath::Square(FMath::Max(Now.Age - 0.2, 0.0) / 0.45);
		Animation->Bones.Add(FName(TEXT("crown")), FTransform(FQuat::Identity,
			FVector(0.0, 0.0, -70.0 * (1.0 - Up) - 130.0 * FMath::Min(Sinks, 1.5)), FVector(0.55 + 0.45 * Up + 0.12 * Now.Age)));
		// A wave runs away over the milk.
		Animation->Bones.Add(FName(TEXT("wave")), FTransform(FQuat::Identity,
			FVector(0.0, 0.0, -14.0 * FMath::Square(Now.Age / SplashLasts)), FVector(0.6 + 1.5 * FMath::Sqrt(Now.Age / SplashLasts))));
		for (int32 Drop = 0; Drop < DropCount; ++Drop)
		{
			const FVector Spot = Now.DropSpeeds[Drop] * Now.Age - FVector(0.0, 0.0, 0.5 * DropGravity * FMath::Square(Now.Age));
			Animation->Bones.Add(BoneOf(TEXT("drop"), Drop), FTransform(Spot));
		}
	}
}

void ASumoStage::Excite(double Amount)
{
	Excited = FMath::Max(Excited, FMath::Min(Amount, 1.5));
}

void ASumoStage::Update(double Seconds)
{
	Clock += Seconds;
	// They calm down in about two seconds.
	Excited *= FMath::Exp(-1.3 * Seconds);
	const bool bCookie = Place == ESumoPlace::Cookie;
	if (USumoAnimInstance* Animation = Cast<USumoAnimInstance>(Around->GetAnimInstance()))
	{
		const int32 Count = bCookie ? FanCount : CrowdCount;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			// Each at a beat of their own, so they never jump as one.
			const double Beat = 5.2 + 0.7 * FMath::Sin(2.4 * Index);
			const double Hop = FMath::Abs(FMath::Sin(Clock * Beat + 1.9 * Index));
			const double Sways = 3.0 * FMath::Sin(Clock * 1.7 + 2.3 * Index);
			// Whoever holds on to the glass can't jump as high.
			const double High = (bCookie ? 24.0 : 46.0) * FMath::Min(Excited, 1.0) * Hop;
			Animation->Bones.Add(BoneOf(bCookie ? TEXT("fan") : TEXT("crowd"), Index),
				FTransform(FVector(bCookie ? Sways : 0.0, 0.0, High + 1.5 + 0.5 * Sways)));
		}
	}
	UpdateSplashes(Seconds);
}
