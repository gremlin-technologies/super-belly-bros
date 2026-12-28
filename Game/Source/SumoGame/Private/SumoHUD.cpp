#include "SumoHUD.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "SumoGameMode.h"

#include "sumo/Sim.h"

void ASumoHUD::DrawHUD()
{
	Super::DrawHUD();

	const ASumoGameMode* Game = GetWorld()->GetAuthGameMode<ASumoGameMode>();
	if (!Game)
	{
		return;
	}
	const sumo::SimState& State = Game->GetMatchState();

	const double Now = GetWorld()->GetRealTimeSeconds();
	if (Now - MeasuredSince >= 1.0)
	{
		TicksPerSecond = (State.tick - TickThen) / (Now - MeasuredSince);
		MeasuredSince = Now;
		TickThen = State.tick;
	}

	const FString Text = FString::Printf(TEXT("Tick %u   %.0f per second   Hash %016llX"), State.tick, TicksPerSecond,
		static_cast<unsigned long long>(sumo::HashState(State)));
	DrawText(Text, FLinearColor::White, 24.0f, 20.0f, GEngine->GetMediumFont());

	const FString Message = Game->GetLinkMessage();
	if (!Message.IsEmpty())
	{
		DrawText(Message, FLinearColor::Yellow, 24.0f, 48.0f, GEngine->GetLargeFont());
	}
	const FString Problem = Game->GetTuningProblem();
	if (!Problem.IsEmpty())
	{
		DrawText(Problem, FLinearColor::Yellow, 24.0f, 80.0f, GEngine->GetLargeFont());
	}
}
