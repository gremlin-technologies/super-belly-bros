#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"

#include "sumo/LocalMatch.h"

#include "SumoGameMode.generated.h"

class ASumoArena;
class ASumoWrestler;

// Builds the scene in code when play starts, so the project needs no map of its own.
// Then, every frame: read the controls, let the core run its ticks, show the result.
UCLASS()
class SUMOGAME_API ASumoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASumoGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// For showing only. Nothing outside the core can change a match.
	const sumo::LocalMatch& GetMatch() const { return Match; }

private:
	void ShowMatch();

	sumo::LocalMatch Match;

	UPROPERTY(Transient)
	TObjectPtr<ASumoArena> Arena;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ASumoWrestler>> Wrestlers;
};
