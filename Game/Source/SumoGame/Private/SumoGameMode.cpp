#include "SumoGameMode.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "SumoArena.h"
#include "SumoControls.h"
#include "SumoHUD.h"
#include "SumoUnits.h"
#include "SumoWrestler.h"

ASumoGameMode::ASumoGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	// The wrestlers live in the core's match state, not in pawns.
	DefaultPawnClass = nullptr;
	HUDClass = ASumoHUD::StaticClass();
}

void ASumoGameMode::StartPlay()
{
	Super::StartPlay();

	UWorld* World = GetWorld();
	Arena = World->SpawnActor<ASumoArena>();

	const FLinearColor Colors[sumo::kPlayerCount] = {
		FLinearColor(0.80f, 0.12f, 0.08f),
		FLinearColor(0.05f, 0.25f, 0.80f),
	};
	for (const FLinearColor& Color : Colors)
	{
		if (ASumoWrestler* Wrestler = World->SpawnActor<ASumoWrestler>())
		{
			Wrestler->SetColor(Color);
			Wrestlers.Add(Wrestler);
		}
	}
	ShowMatch();

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Player = It->Get();
		if (Player && Arena)
		{
			Player->bAutoManageActiveCameraTarget = false;
			Player->SetViewTarget(Arena);
		}
	}
}

void ASumoGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	sumo::SimInputs Inputs;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		Inputs = SumoControls::Read(*Player);
	}
	const int64 Nanoseconds = FMath::RoundToInt64(static_cast<double>(DeltaSeconds) * 1.0e9);
	Match.Advance(Nanoseconds, [&Inputs](uint32) { return Inputs; });
	ShowMatch();
}

void ASumoGameMode::ShowMatch()
{
	for (int32 Index = 0; Index < Wrestlers.Num(); ++Index)
	{
		Wrestlers[Index]->SetActorLocation(SumoUnits::ToWorld(Match.ShownPosition(Index)));
	}
}
