#include "SumoHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "SumoGameMode.h"

#include "sumo/Sim.h"

namespace
{
// In centimeters, over the top of a wrestler's head.
constexpr double MarkerHeight = 260.0;
}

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
	DrawCentered(FString::Printf(TEXT("P1 %u : %u P2"), Red.wins, Blue.wins), 20.0f, 0.5f * Canvas->ClipX);
	if (State.reset > 0)
	{
		const bool bBoth = Red.out != 0 && Blue.out != 0;
		DrawCentered(bBoth ? TEXT("Same moment! Again") : (Red.out != 0 ? TEXT("P2 wins the round") : TEXT("P1 wins the round")),
			70.0f, 0.5f * Canvas->ClipX);
	}

	const FLinearColor Colors[] = {FLinearColor(1.0f, 0.35f, 0.3f), FLinearColor(0.35f, 0.6f, 1.0f)};
	for (int32 Player = 0; Player < static_cast<int32>(sumo::kPlayerCount); ++Player)
	{
		// A name over each head, for anyone who can't tell the colors apart.
		const FVector Head = Project(Game->GetShownLocation(Player) + FVector(0.0, 0.0, MarkerHeight), false);
		DrawCentered(FString::Printf(TEXT("P%d"), Player + 1), Head.Y, Head.X, Colors[Player]);
		const FString Seat = Game->GetSeatMessage(Player);
		if (!Seat.IsEmpty())
		{
			DrawCentered(Seat, Canvas->ClipY - 130.0f + 50.0f * Player, 0.5f * Canvas->ClipX, Colors[Player]);
		}
	}

#if !UE_BUILD_SHIPPING
	DrawText(FString::Printf(TEXT("Preset: %s   F2 next   F1 sliders"), *Game->GetPresetName()), FLinearColor::White, 24.0f,
		Canvas->ClipY - 40.0f, GEngine->GetMediumFont());
#endif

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

void ASumoHUD::DrawCentered(const FString& Text, float Top, float Middle, const FLinearColor& Color)
{
	constexpr float Scale = 2.0f;
	UFont* Font = GEngine->GetLargeFont();
	float Width = 0.0f;
	float Height = 0.0f;
	GetTextSize(Text, Width, Height, Font, Scale);
	DrawText(Text, Color, Middle - 0.5f * Width, Top, Font, Scale);
}
