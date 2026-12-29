#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SumoLook.h"
#include "SumoWrestler.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FSumoAct;
struct FSumoPose;

// Shows one wrestler: a head, a body and shoes from Art/wrestler, or a plain capsule with a belly, two eyes and
// a hat. It only goes where it's told: the match in the core decides where that is, the show how
// it stands and the acting what it does.
UCLASS()
class SUMOGAME_API ASumoWrestler : public AActor
{
	GENERATED_BODY()

public:
	ASumoWrestler();

	// The color and the hat that go with a seat. The hats have different outlines, for anyone
	// who can't tell the colors apart.
	void SetPlayer(int32 Player);
	static FLinearColor GetPlayerColor(int32 Player);
	virtual void BeginPlay() override;

	// Trades the capsule for the models that were made in Blender, dressed in this look. Without
	// them it stays as it was and returns false. Call it after BeginPlay, as often as you like.
	bool Wear(const FSumoLook& Look);
	// The head, the body or the shoes, or nothing for a capsule.
	const USkeletalMeshComponent* GetPart(ESumoPick Pick) const;
	// The ring of the player's color on the floor.
	const USkeletalMeshComponent* GetMark() const { return Mark; }

	void ShowPose(const FSumoPose& Pose, const FSumoAct& Act);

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

	// Two parts for each player, in order. Only one pair shows.
	UPROPERTY(VisibleAnywhere, Category = "Sumo")
	TArray<TObjectPtr<UStaticMeshComponent>> Hats;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;

	// The head, the body and the shoes, in the order of ESumoPick. Each has the bones it needs,
	// and all of them hear the same from the acting.
	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> Parts;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Mark;

	FSumoLook Worn;
	bool bTried = false;
	bool bWorn = false;

	// One for all of it.
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Dye;

	USkeletalMeshComponent* AddModel(const TCHAR* Name);
	void ShowModelPose(const FSumoPose& Pose, const FSumoAct& Act);

	FLinearColor Color = FLinearColor::Gray;
};
