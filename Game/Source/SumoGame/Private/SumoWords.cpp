#include "SumoWords.h"

#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "SumoShow.h"
#include "SumoUnits.h"

DEFINE_LOG_CATEGORY_STATIC(LogSumoWords, Log, All);

namespace
{
// In seconds. Long enough to read on a couch, and gone before the next hit.
constexpr double Lasts = 0.75;
constexpr double Grows = 0.09;
constexpr double Shrinks = 0.12;
// In centimeters.
constexpr double Height = 215.0;
constexpr double TowardCamera = 190.0;
constexpr double PastEdge = 130.0;
// How long someone falls before it goes kerplunk.
constexpr double FallTime = 0.35;

double ToNumber(sumo::Fixed Value)
{
	return static_cast<double>(Value.Raw()) / sumo::Fixed::kOneRaw;
}

const TCHAR* NameOf(ASumoWords::EWord Word)
{
	static const TCHAR* const Names[] = {TEXT("Boop"), TEXT("Bop"), TEXT("Bam"), TEXT("Whap"), TEXT("Wham"),
		TEXT("Bonk"), TEXT("Kerplunk")};
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(ASumoWords::EWord::Count));
	return Names[static_cast<int32>(Word)];
}
}

ASumoWords::ASumoWords()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

bool ASumoWords::LoadModels()
{
	Models.Reset();
	for (int32 Index = 0; Index < static_cast<int32>(EWord::Count); ++Index)
	{
		const TCHAR* Name = NameOf(static_cast<EWord>(Index));
		// Art/import makes them from Art/words.
		const FString Path = FString::Printf(TEXT("/Game/Art/SK_Word_%s.SK_Word_%s"), Name, Name);
		USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *Path);
		if (!Mesh)
		{
			UE_LOG(LogSumoWords, Error, TEXT("Sumo has no model at %s."), *Path);
			Models.Reset();
			return false;
		}
		USkeletalMeshComponent* Model = NewObject<USkeletalMeshComponent>(this, *FString::Printf(TEXT("Word%s"), Name));
		Model->SetupAttachment(RootComponent);
		Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Model->SetCastShadow(false);
		Model->SetSkeletalMesh(Mesh);
		Model->SetVisibility(false);
		Model->RegisterComponent();
		Models.Add(Model);
		UE_LOG(LogSumoWords, Display, TEXT("Sumo model %s"), *Mesh->GetName());
	}
	return true;
}

ASumoWords::EWord ASumoWords::ForHit(double Strength)
{
	// A fifth of all hits between bots is softer than the first of these, and each word after it
	// gets about as many as the next. 1 is a full launch into a standing wrestler.
	constexpr double Least[] = {0.17, 0.38, 0.55, 0.75, 0.95};
	EWord Word = EWord::Count;
	for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Least)); ++Index)
	{
		Word = Strength >= Least[Index] ? static_cast<EWord>(Index) : Word;
	}
	return Word;
}

void ASumoWords::OnEvent(const sumo::SimEvent& Event)
{
	using EType = sumo::SimEvent::Type;
	const double Strength = ToNumber(Event.strength);
	const FVector Spot = SumoUnits::ToWorld(Event.position);
	switch (Event.type)
	{
	case EType::kBlocked:
	case EType::kPerfectBlock:
	case EType::kPerfectBump:
		bBonks = true;
		break;
	case EType::kBellyHit:
	{
		const EWord Word = bBonks ? EWord::Bonk : ForHit(Strength);
		bBonks = false;
		if (Word != EWord::Count)
		{
			Say(Word, Spot + FVector(0.0, 0.0, Height), 0.55 + 0.3 * FMath::Min(Strength, 1.5));
		}
		break;
	}
	case EType::kRingOut:
		Say(EWord::Kerplunk, Spot + SumoUnits::ToWorld(Event.direction).GetSafeNormal() * PastEdge, 0.85, FallTime);
		break;
	case EType::kRoundStarted:
		bBonks = false;
		break;
	default:
		break;
	}
}

void ASumoWords::Say(EWord Word, const FVector& Spot, double Size, double Wait)
{
	FSaying& Saying = Sayings[static_cast<int32>(Word)];
	Saying.Spot = Spot;
	Saying.Size = Size;
	Saying.Age = -Wait;
	Saying.bSays = true;
	// One leans left and the next one right.
	Saying.Tilt = ++Said % 2 == 0 ? 7.0 : -5.0;
}

void ASumoWords::Update(double Seconds, const FSumoCameraPose& Camera)
{
	for (int32 Index = 0; Index < Models.Num(); ++Index)
	{
		FSaying& Saying = Sayings[Index];
		if (Saying.bSays)
		{
			Saying.Age += Seconds;
			Saying.bSays = Saying.Age < Lasts;
		}
		const bool bShows = Saying.bSays && Saying.Age >= 0.0;
		Models[Index]->SetVisibility(bShows);
		if (!bShows)
		{
			continue;
		}
		// Springs up a little too big, and is gone in a blink.
		const double Up = FMath::Clamp(Saying.Age / Grows, 0.3, 1.0);
		const double Settle = 1.0 + 0.22 * FMath::Exp(-11.0 * Saying.Age) * FMath::Cos(34.0 * Saying.Age);
		const double Down = FMath::Clamp((Lasts - Saying.Age) / Shrinks, 0.05, 1.0);
		const FVector ToCamera = (Camera.Location - Saying.Spot).GetSafeNormal();
		// Flat against the picture, in front of whoever stands there. The models face along Y.
		const FQuat Facing = FQuat(FRotationMatrix::MakeFromXZ(-Camera.Rotation.Vector(),
			FRotationMatrix(Camera.Rotation).GetUnitAxis(EAxis::Z))) * FQuat(FVector(1.0, 0.0, 0.0), FMath::DegreesToRadians(Saying.Tilt));
		Models[Index]->SetWorldTransform(FTransform(Facing * FQuat(FVector(0.0, 0.0, 1.0), -0.5 * UE_DOUBLE_PI),
			Saying.Spot + ToCamera * TowardCamera, FVector(Saying.Size * Up * Settle * Down)));
	}
}

const USkeletalMeshComponent* ASumoWords::GetShown(EWord Word) const
{
	const int32 Index = static_cast<int32>(Word);
	return Models.IsValidIndex(Index) && Models[Index]->IsVisible() ? Models[Index].Get() : nullptr;
}
