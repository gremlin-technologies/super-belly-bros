#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SumoDust.generated.h"

class UStaticMeshComponent;

// Sand that flies up from a hit: small balls that shrink as they fall.
UCLASS()
class SUMOGAME_API ASumoDust : public AActor
{
	GENERATED_BODY()

public:
	ASumoDust();

	virtual void BeginPlay() override;

	// Sand on clay, crumbs on a cookie.
	void SetColor(const FLinearColor& Color);
	// Amount is 1 for a full hit.
	void Puff(const FVector& Spot, double Amount);
	void Update(float Seconds);

private:
	static constexpr int32 GrainCount = 48;

	struct FGrain
	{
		FVector Speed = FVector::ZeroVector;
		float Left = 0.0f;
		float Lasts = 1.0f;
		float Size = 0.0f;
	};

	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TArray<TObjectPtr<UStaticMeshComponent>> Meshes;

	FGrain Grains[GrainCount];
	int32 NextGrain = 0;
};
