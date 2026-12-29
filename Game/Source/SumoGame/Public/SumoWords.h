#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "sumo/Sim.h"

#include "SumoWords.generated.h"

class USkeletalMeshComponent;
struct FSumoCameraPose;

// The words that pop up when bellies meet: flat drawings that always face the camera.
UCLASS()
class SUMOGAME_API ASumoWords : public AActor
{
	GENERATED_BODY()

public:
	// Every one has a model in Art/words. The first five go from the gentlest hit to the hardest.
	enum class EWord : uint8
	{
		Boop,
		Bop,
		Bam,
		Whap,
		Wham,
		// Someone bounced off a block, or into perfect timing.
		Bonk,
		// Over the edge.
		Kerplunk,
		Count,
	};

	ASumoWords();

	// Without the models there are no words, and this returns false.
	bool LoadModels();
	void OnEvent(const sumo::SimEvent& Event);
	void Update(double Seconds, const FSumoCameraPose& Camera);

	// Count for a hit too soft for a word.
	static EWord ForHit(double Strength);
	// Nothing while it isn't there.
	const USkeletalMeshComponent* GetShown(EWord Word) const;

private:
	struct FSaying
	{
		FVector Spot = FVector::ZeroVector;
		double Size = 1.0;
		double Tilt = 0.0;
		// Seconds since it came up. Less than 0 is still to come.
		double Age = 0.0;
		bool bSays = false;
	};

	void Say(EWord Word, const FVector& Spot, double Size, double Wait = 0.0);

	// One for each word. A second BONK takes the first one's place.
	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> Models;

	FSaying Sayings[static_cast<int32>(EWord::Count)];
	int32 Said = 0;
	// A block or a perfect bump comes right before its hit, and has the last word.
	bool bBonks = false;
};
