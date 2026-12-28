#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "sumo/Fixed.h"

#include "SumoArena.generated.h"

class UCameraComponent;
class UDirectionalLightComponent;
class UStaticMeshComponent;

// The ring, the lights and the match camera.
UCLASS()
class SUMOGAME_API ASumoArena : public AActor
{
	GENERATED_BODY()

public:
	ASumoArena();

	virtual void OnConstruction(const FTransform& Transform) override;

	void SetRingRadius(sumo::Fixed Meters);

private:
	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TObjectPtr<UStaticMeshComponent> Ring;

	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TObjectPtr<UDirectionalLightComponent> KeyLight;

	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TObjectPtr<UDirectionalLightComponent> FillLight;

	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TObjectPtr<UCameraComponent> Camera;
};
