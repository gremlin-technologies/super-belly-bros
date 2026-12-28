#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SumoGameMode.generated.h"

class ASumoArena;

// Builds the scene in code when play starts, so the project needs no map of its own.
UCLASS()
class SUMOGAME_API ASumoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASumoGameMode();

	virtual void StartPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<ASumoArena> Arena;
};
