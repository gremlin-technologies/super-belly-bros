#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "sumo/Sim.h"

#include "SumoArena.generated.h"

class UCameraComponent;
class UDirectionalLightComponent;
class UStaticMeshComponent;
struct FSumoCameraPose;

// The ring, the lights and the match camera.
UCLASS()
class SUMOGAME_API ASumoArena : public AActor
{
	GENERATED_BODY()

public:
	ASumoArena();

	virtual void OnConstruction(const FTransform& Transform) override;

	// The ring as it is now. While the edge warns, the part that will drop turns red and shakes.
	void ShowRing(const sumo::Ring& Now, double Time);
	// Breaks off what is outside of this, in centimeters from the middle. Only for show.
	void DropEdge(double Inner);
	// The bench for whoever is out, which only a match of more than two needs. The radius is the
	// whole ring's, so the bench stays where it is when the ring shrinks.
	void ShowBench(bool bShow, sumo::Fixed WholeRing);
	// Moves the falling pieces.
	void Update(double Seconds);
	void ShowCamera(const FSumoCameraPose& Pose);

private:
	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TObjectPtr<UStaticMeshComponent> Ring;

	static void SetRadius(UStaticMeshComponent* Disc, double Radius);

	// The ring as it was last shown, in centimeters.
	double ShownRadius = 0.0;

	// The outer part while it warns: a wider disc just under the top of the ring.
	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TObjectPtr<UStaticMeshComponent> Edge;

	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TArray<TObjectPtr<UStaticMeshComponent>> Pieces;

	struct FPiece
	{
		FVector Speed = FVector::ZeroVector;
		FRotator Spin = FRotator::ZeroRotator;
		double Left = 0.0;
	};
	static constexpr int32 PieceCount = 28;
	FPiece Falling[PieceCount];

	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TObjectPtr<UStaticMeshComponent> Bench;

	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TObjectPtr<UDirectionalLightComponent> KeyLight;

	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TObjectPtr<UDirectionalLightComponent> FillLight;

	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TObjectPtr<UCameraComponent> Camera;
};
