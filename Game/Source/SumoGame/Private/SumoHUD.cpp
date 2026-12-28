#include "SumoHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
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

	const sumo::Wrestler& Red = State.wrestlers[0];
	const sumo::Wrestler& Blue = State.wrestlers[1];
	DrawCentered(FString::Printf(TEXT("Red %u : %u Blue"), Red.wins, Blue.wins), 20.0f);
	if (State.reset > 0)
	{
		const bool bBoth = Red.out != 0 && Blue.out != 0;
		DrawCentered(bBoth ? TEXT("Same moment! Again") : (Red.out != 0 ? TEXT("Blue wins the round") : TEXT("Red wins the round")),
			70.0f);
	}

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

void ASumoHUD::DrawCentered(const FString& Text, float Top)
{
	constexpr float Scale = 2.0f;
	UFont* Font = GEngine->GetLargeFont();
	float Width = 0.0f;
	float Height = 0.0f;
	GetTextSize(Text, Width, Height, Font, Scale);
	DrawText(Text, FLinearColor::White, 0.5f * (Canvas->ClipX - Width), Top, Font, Scale);
}
