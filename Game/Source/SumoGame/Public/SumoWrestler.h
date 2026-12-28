#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SumoWrestler.generated.h"

class UStaticMeshComponent;

// Shows one wrestler as a plain capsule. It only goes where it's told: the match in the
// core decides where that is.
UCLASS()
class SUMOGAME_API ASumoWrestler : public AActor
{
	GENERATED_BODY()

public:
	ASumoWrestler();

	void SetColor(const FLinearColor& Color);

private:
	// Unreal has no plain capsule shape, so it's a cylinder with a ball at each end.
	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;
};
