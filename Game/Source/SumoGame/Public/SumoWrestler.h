#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SumoWrestler.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FSumoPose;

// Shows one wrestler as a plain capsule with a belly and two eyes. It only goes where it's
// told: the match in the core decides where that is, and the show how it looks.
UCLASS()
class SUMOGAME_API ASumoWrestler : public AActor
{
	GENERATED_BODY()

public:
	ASumoWrestler();

	void SetColor(const FLinearColor& InColor);
	void ShowPose(const FSumoPose& Pose);

private:
	UStaticMeshComponent* AddPart(const TCHAR* Name, UStaticMesh* Mesh, UMaterialInterface* Material,
		const FVector& Location, const FVector& Size);

	// Between the feet. Everything else hangs on it, so squashing it squashes all.
	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TObjectPtr<USceneComponent> Feet;

	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TObjectPtr<UStaticMeshComponent> Belly;

	// Unreal has no plain capsule shape, so it's a cylinder with a ball at each end.
	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TArray<TObjectPtr<UStaticMeshComponent>> Skin;

	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TArray<TObjectPtr<UStaticMeshComponent>> Eyes;

	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TArray<TObjectPtr<UStaticMeshComponent>> Pupils;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;

	FLinearColor Color = FLinearColor::Gray;
};
