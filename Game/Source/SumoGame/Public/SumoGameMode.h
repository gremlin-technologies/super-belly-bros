#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SumoLaunchOptions.h"
#include "SumoTuning.h"

#include "sumo/LocalMatch.h"
#include "sumo/LockstepMatch.h"
#include "sumo/Transport.h"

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
	const sumo::SimState& GetMatchState() const;
	// What the player should know about the link, or nothing when all is well.
	FString GetLinkMessage() const;
	// What's wrong with the tuning files, or nothing.
	FString GetTuningProblem() const;

private:
	void StartLink();
	void StartTuning();
	void UseTuning();
	void Advance(int64 Nanoseconds);
	void ShowMatch();
	void ReportHashes();
	void TakePicture();
	void HoldKeys();
	void ReportPositions();

	FSumoLaunchOptions Options;

	TUniquePtr<FSumoTuning> Tuning;

	// Play on this machine only.
	sumo::LocalMatch LocalMatch;

	// Play with another copy. The match uses the link, so the link goes first.
	TUniquePtr<sumo::Transport> Link;
	TUniquePtr<sumo::LockstepMatch> LinkedMatch;

	// The next tick whose hash goes to the log.
	uint32 NextReportTick = 0;

	bool bAskedForPicture = false;
	bool bHoldingKeys = false;

	UPROPERTY(Transient)
	TObjectPtr<ASumoArena> Arena;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ASumoWrestler>> Wrestlers;
};
