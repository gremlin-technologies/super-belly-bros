#include "SumoStage.h"

#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SumoAnimInstance.h"
#include "SumoShow.h"

DEFINE_LOG_CATEGORY_STATIC(LogSumoStage, Log, All);

namespace
{
// The ring everything around it was made for.
constexpr double UsualRing = 455.0;

// Art/arena/floor.py has these too. An edge is built this wide, and its shape `wide` moves it out by
// this much more. The top knows how far out each point is, where 1 is this many centimeters.
constexpr double HomeRadius = 60.0;
constexpr double WideReach = 900.0;
constexpr double FarOut = 1000.0;
// How far in from the edge the rim of a whole ring starts. The top goes a little further than that.
constexpr double RimWidth = 54.0;
constexpr double UnderRim = 2.0;
// On the cookie it covers the ends of what's pressed into it.
constexpr double UnderCookieRim = 13.0;
// Two breaks in the same place would flicker.
constexpr double BreakGap = 0.8;

// Art/arena/milk.py has these too.
constexpr double MilkSurface = -114.0;
constexpr double GlassRadius = 800.0;
constexpr int32 FanCount = 6;
// Art/arena/hall.py has these too: the floor, and the first row of people.
constexpr double HallGround = -140.0;
constexpr double FirstRow = 850.0;
constexpr int32 CrowdCount = 8;

// In seconds.
constexpr double SplashLasts = 1.1;
constexpr double DropGravity = 1500.0;
constexpr double LooseLasts = 1.0;
// How deep the part that broke off goes in that time, and how far it tips, in degrees.
constexpr double LooseDepth = 175.0;
constexpr double LooseTips = 4.0;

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

USkeletalMeshComponent* ASumoStage::AddModel(const FString& Name, USkeletalMesh* Mesh, bool bMoves, USceneComponent* Parent)
{
	USkeletalMeshComponent* Model = NewObject<USkeletalMeshComponent>(this, *Name);
	Model->SetupAttachment(Parent ? Parent : RootComponent.Get());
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
	USkeletalMesh* EdgeMesh = Load(TEXT("Edge"));
	USkeletalMesh* GlassMesh = bCookie ? Load(TEXT("Glass")) : nullptr;
	USkeletalMesh* SplashMesh = bCookie ? Load(TEXT("Splash")) : nullptr;
	if (!FloorMesh || !AroundMesh || !BenchMesh || !EdgeMesh || (bCookie && (!GlassMesh || !SplashMesh)))
	{
		return false;
	}

	Loose = NewObject<USceneComponent>(this, TEXT("Loose"));
	Loose->SetupAttachment(RootComponent);
	Loose->RegisterComponent();
	Top = AddModel(TEXT("Top"), FloorMesh, false);
	Edge = AddModel(TEXT("Edge"), EdgeMesh, true);
	LooseTop = AddModel(TEXT("LooseTop"), FloorMesh, false, Loose);
	LooseEdge = AddModel(TEXT("LooseEdge"), EdgeMesh, true, Loose);
	LooseBreak = AddModel(TEXT("LooseBreak"), EdgeMesh, true, Loose);
	UMaterialInterface* Paint = FloorMesh->GetMaterials()[0].MaterialInterface;
	TopDye = UMaterialInstanceDynamic::Create(Paint, this);
	LooseDye = UMaterialInstanceDynamic::Create(Paint, this);
	LooseEdgeDye = UMaterialInstanceDynamic::Create(Paint, this);
	Top->SetMaterial(0, TopDye);
	LooseTop->SetMaterial(0, LooseDye);
	LooseEdge->SetMaterial(0, LooseEdgeDye);
	LooseBreak->SetMaterial(0, LooseEdgeDye);
	for (UMaterialInstanceDynamic* Dye : {LooseDye.Get(), LooseEdgeDye.Get()})
	{
		Dye->SetVectorParameterValue(TEXT("Glow"), FLinearColor(0.8f, 0.05f, 0.02f));
	}
	for (USkeletalMeshComponent* Model : {Edge.Get(), LooseEdge.Get(), LooseBreak.Get()})
	{
		// Unreal goes by the size it was built with, and `wide` makes it much bigger.
		Model->SetBoundsScale(static_cast<float>((HomeRadius + WideReach) / HomeRadius));
	}
	Loose->SetVisibility(false, true);
	Around = AddModel(TEXT("Around"), AroundMesh, true);
	// There are too many of them for shadows of their own.
	Around->SetCastShadow(false);
	Bench = AddModel(TEXT("Bench"), BenchMesh, false);
	Bench->SetVisibility(false);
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

bool ASumoStage::IsWhole(double Radius) const
{
	return Radius > WholeRing - 1.0;
}

void ASumoStage::SetCut(UMaterialInstanceDynamic* Dye, double Inner, double Outer) const
{
	const double Last = IsWhole(Outer) ? Outer - RimWidth + (Place == ESumoPlace::Cookie ? UnderCookieRim : UnderRim) : Outer;
	Dye->SetScalarParameterValue(TEXT("Inner"), static_cast<float>(Inner / FarOut));
	Dye->SetScalarParameterValue(TEXT("Outer"), static_cast<float>(Last / FarOut));
}

void ASumoStage::SetEdge(USkeletalMeshComponent* Model, double Radius, bool bBroken) const
{
	Model->SetMorphTarget(TEXT("wide"), static_cast<float>((Radius - HomeRadius) / WideReach));
	if (USumoAnimInstance* Animation = Cast<USumoAnimInstance>(Model->GetAnimInstance()))
	{
		Animation->Bones.Add(FName(TEXT("rim")), bBroken ? TuckedAway(30.0) : FTransform::Identity);
		Animation->Bones.Add(FName(TEXT("wall")), bBroken ? FTransform::Identity : TuckedAway(30.0));
	}
}

void ASumoStage::SetLoose(double Inner, double Outer)
{
	SetCut(LooseDye, Inner, Outer);
	SetEdge(LooseEdge, Outer, !IsWhole(Outer));
	SetEdge(LooseBreak, Inner + BreakGap, true);
}

void ASumoStage::ShowFloor(double Radius, bool bWarns, double WarningRadius, double Time)
{
	SetCut(TopDye, -FarOut, Radius);
	SetEdge(Edge, IsWhole(Radius) ? Radius : Radius - BreakGap, !IsWhole(Radius));
	if (bWarns)
	{
		LooseFor = -1.0;
		SetLoose(Radius, WarningRadius);
		// Never higher than the rest, or it would hide where the edge will be.
		Loose->SetRelativeTransform(FTransform(FVector(1.5 * FMath::Sin(Time * 70.0), 1.5 * FMath::Sin(Time * 91.0),
			-2.0 + 1.0 * FMath::Sin(Time * 57.0))));
		const float Red = static_cast<float>(0.5 + 0.15 * FMath::Sin(Time * 16.0));
		LooseDye->SetScalarParameterValue(TEXT("GlowAmount"), Red);
		LooseEdgeDye->SetScalarParameterValue(TEXT("GlowAmount"), Red);
	}
	Loose->SetVisibility(bWarns || LooseFor >= 0.0, true);
}

void ASumoStage::Break(double Inner, double Outer)
{
	if (Outer < Inner + 1.0)
	{
		return;
	}
	SetLoose(Inner, Outer);
	LooseFor = 0.0;
	LooseWay = FMath::FRandRange(0.0, 360.0);
	LooseDye->SetScalarParameterValue(TEXT("GlowAmount"), 0.0f);
	LooseEdgeDye->SetScalarParameterValue(TEXT("GlowAmount"), 0.0f);
	Loose->SetRelativeTransform(FTransform::Identity);
	Loose->SetVisibility(true, true);
	// Milk flies up all around it.
	constexpr int32 Spots = 7;
	for (int32 Spot = 0; Spot < Spots && !SplashModels.IsEmpty(); ++Spot)
	{
		StartSplash(FRotator(0.0, LooseWay + 360.0 * Spot / Spots, 0.0).Vector() * (Outer + 8.0), FMath::FRandRange(0.5, 0.75));
	}
}

void ASumoStage::UpdateLoose(double Seconds)
{
	if (LooseFor < 0.0)
	{
		return;
	}
	LooseFor += Seconds;
	const double Share = LooseFor / LooseLasts;
	if (Share >= 1.0)
	{
		LooseFor = -1.0;
		Loose->SetVisibility(false, true);
		return;
	}
	// One side goes down first.
	const FVector Axis = FRotator(0.0, LooseWay, 0.0).Vector();
	const double Tips = LooseTips * FMath::Min(3.0 * Share, 1.0);
	Loose->SetRelativeTransform(FTransform(FQuat(Axis, FMath::DegreesToRadians(Tips)),
		FVector(0.0, 0.0, -LooseDepth * FMath::Pow(Share, 1.5))));
}

double ASumoStage::GrownFor(double InWholeRing)
{
	// FSumoShow::RestingCamera backs off by the same.
	return FMath::Max(InWholeRing / UsualRing, 1.0);
}

void ASumoStage::FitAround(double InWholeRing)
{
	WholeRing = InWholeRing;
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

FSumoSurroundings ASumoStage::GetSurroundings(ESumoPlace Which, double InWholeRing)
{
	const double Grown = GrownFor(InWholeRing);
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
	if (!SplashModels.IsEmpty())
	{
		StartSplash(Spot, FMath::GetMappedRangeValueClamped(FVector2D(300.0, 1200.0), FVector2D(0.8, 1.35), Speed));
	}
}

void ASumoStage::StartSplash(const FVector& Spot, double Size)
{
	FSplash& Now = Splashes[NextSplash];
	USkeletalMeshComponent* Model = SplashModels[NextSplash];
	NextSplash = (NextSplash + 1) % SplashCount;
	Now.Age = 0.0;
	Now.Size = Size;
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
	UpdateLoose(Seconds);
	UpdateSplashes(Seconds);
}
