#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SumoPlace.h"

#include "SumoStage.generated.h"

class UMaterialInstanceDynamic;
class USkeletalMesh;
class USkeletalMeshComponent;
struct FSumoSurroundings;

// One arena, made of the models from Art/arena: the floor of the ring, what's around it, the bench,
// the pieces that break off the edge, and the splashes. Only for show. ASumoArena says how big the
// ring is and when it breaks.
UCLASS()
class SUMOGAME_API ASumoStage : public AActor
{
	GENERATED_BODY()

public:
	ASumoStage();

	// False when a model isn't there.
	bool LoadModels(ESumoPlace InPlace);
	ESumoPlace GetPlace() const { return Place; }
	void SetShown(bool bShow);

	// The floor up to this far from the middle, in centimeters. While the edge warns, the floor of
	// before shakes under it, in red.
	void ShowFloor(double Radius, bool bWarns, double WarningRadius, double Time);
	// Everything around it fits a ring this wide. The camera backs off just as much.
	void FitAround(double WholeRing);
	void ShowBench(bool bShow, const FVector& MiddleOfTop);
	// Someone came down here. Only a place with a liquid does something with it.
	void Splash(const FVector& Spot, double Speed);
	// Whoever watches jumps up. 1 is for a full hit.
	void Excite(double Amount);
	void Update(double Seconds);

	// For whoever goes over the edge, with a ring this wide.
	static FSumoSurroundings GetSurroundings(ESumoPlace Place, double WholeRing);
	// How much bigger than for two players everything around a ring this wide is.
	static double GrownFor(double WholeRing);
	// What flies up from a hit.
	static FLinearColor GetDustColor(ESumoPlace Place);

	// The pieces are boxes of 100 centimeters each way before they're stretched.
	const TArray<TObjectPtr<USkeletalMeshComponent>>& GetPieces() const { return Pieces; }
	double GetPieceHeight() const;
	// For tests.
	const USkeletalMeshComponent* GetFloor() const { return Floor; }
	const USkeletalMeshComponent* GetAround() const { return Around; }

	static constexpr int32 PieceCount = 28;

private:
	USkeletalMesh* Load(const TCHAR* Part);
	USkeletalMeshComponent* AddModel(const FString& Name, USkeletalMesh* Mesh, bool bMoves);
	static void SetFloorRadius(USkeletalMeshComponent* Model, double Radius);
	void UpdateSplashes(double Seconds);

	ESumoPlace Place = ESumoPlace::Hall;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Floor;

	// The floor as it was before the edge warned.
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Edge;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> EdgeDye;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Around;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Glass;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Bench;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> Pieces;

	static constexpr int32 DropCount = 9;
	struct FSplash
	{
		double Age = -1.0;
		double Size = 1.0;
		FVector DropSpeeds[DropCount];
	};
	static constexpr int32 SplashCount = 4;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> SplashModels;

	FSplash Splashes[SplashCount];
	int32 NextSplash = 0;

	double Excited = 0.0;
	double Clock = 0.0;
};
