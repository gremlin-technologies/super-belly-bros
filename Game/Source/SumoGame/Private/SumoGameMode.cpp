#include "SumoGameMode.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "SumoArena.h"

ASumoGameMode::ASumoGameMode()
{
	// The wrestlers live in the core's match state, not in pawns.
	DefaultPawnClass = nullptr;
}

void ASumoGameMode::StartPlay()
{
	Super::StartPlay();

	UWorld* World = GetWorld();
	Arena = World->SpawnActor<ASumoArena>();
	if (!Arena)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* Player = It->Get())
		{
			Player->bAutoManageActiveCameraTarget = false;
			Player->SetViewTarget(Arena);
		}
	}
}
