#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SumoPlace.h"

#include "SumoStage.generated.h"

class UMaterialInstanceDynamic;
class USceneComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
struct FSumoSurroundings;

// One arena, made of the models from Art/arena: the floor of the ring, what's around it, the bench and
// the splashes. Only for show. ASumoArena says how big the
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

	// The floor up to this far from the middle, in centimeters. While the edge warns, the part up to
	// WarningRadius shakes and turns red.
	void ShowFloor(double Radius, bool bWarns, double WarningRadius, double Time);
	// That part breaks off, and drops in one piece.
	void Break(double Inner, double Outer);
	// Everything around it fits a ring this wide. The camera backs off just as much.
	void FitAround(double InWholeRing);
	void ShowBench(bool bShow, const FVector& MiddleOfTop);
	// Someone came down here. Only a place with a liquid does something with it.
	void Splash(const FVector& Spot, double Speed);
	// Whoever watches jumps up. 1 is for a full hit.
	void Excite(double Amount);
	void Update(double Seconds);

	// For whoever goes over the edge, with a ring this wide.
	static FSumoSurroundings GetSurroundings(ESumoPlace Which, double InWholeRing);
	// How much bigger than for two players everything around a ring this wide is.
	static double GrownFor(double InWholeRing);
	// What flies up from a hit.
	static FLinearColor GetDustColor(ESumoPlace Which);

	// For tests.
	const USkeletalMeshComponent* GetTop() const { return Top; }
	const USkeletalMeshComponent* GetEdge() const { return Edge; }
	const USkeletalMeshComponent* GetLooseTop() const { return LooseTop; }
	const USkeletalMeshComponent* GetAround() const { return Around; }

private:
	USkeletalMesh* Load(const TCHAR* Part);
	USkeletalMeshComponent* AddModel(const FString& Name, USkeletalMesh* Mesh, bool bMoves, USceneComponent* Parent = nullptr);
	bool IsWhole(double Radius) const;
	// The floor between these two.
	void SetCut(UMaterialInstanceDynamic* Dye, double Inner, double Outer) const;
	// What stands under the cut, this far out.
	void SetEdge(USkeletalMeshComponent* Model, double Radius, bool bBroken) const;
	void SetLoose(double Inner, double Outer);
	void UpdateLoose(double Seconds);
	void StartSplash(const FVector& Spot, double Size);
	void UpdateSplashes(double Seconds);

	ESumoPlace Place = ESumoPlace::Hall;

	// The top of the ring, and the edge under it.
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Top;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TopDye;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Edge;

	// The part that warns, and then drops: a top of its own, its edge, and the break on the inside.
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> Loose;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> LooseTop;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> LooseEdge;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> LooseBreak;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LooseDye;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LooseEdgeDye;

	// Seconds since it broke off, or less than 0.
	double LooseFor = -1.0;
	// Which way it tips.
	double LooseWay = 0.0;
	double WholeRing = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Around;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Glass;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Bench;

	static constexpr int32 DropCount = 9;
	struct FSplash
	{
		double Age = -1.0;
		double Size = 1.0;
		FVector DropSpeeds[DropCount];
	};
	static constexpr int32 SplashCount = 10;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> SplashModels;

	FSplash Splashes[SplashCount];
	int32 NextSplash = 0;

	double Excited = 0.0;
	double Clock = 0.0;
};
