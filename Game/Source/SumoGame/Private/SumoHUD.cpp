#include "SumoHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "SumoGameMode.h"
#include "SumoWrestler.h"

#include "sumo/Sim.h"

namespace
{
// In centimeters, over the top of a wrestler's head.
constexpr double MarkerHeight = 340.0;
constexpr float BetweenScores = 180.0f;

// Lighter than on the body, so it reads on a dark background.
FLinearColor TextColor(int32 Player)
{
	return FMath::Lerp(ASumoWrestler::GetPlayerColor(Player), FLinearColor::White, 0.35f);
}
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

	const int32 Players = static_cast<int32>(State.players);
	const float Middle = 0.5f * Canvas->ClipX;
	int32 Winner = INDEX_NONE;
	for (int32 Player = 0; Player < Players; ++Player)
	{
		const FLinearColor Color = TextColor(Player);
		DrawCentered(FString::Printf(TEXT("P%d  %u"), Player + 1, State.wrestlers[Player].wins), 20.0f,
			Middle + BetweenScores * (Player - 0.5f * (Players - 1)), Color);
		Winner = State.wrestlers[Player].out == 0 ? Player : Winner;

		// A name over each head, for anyone who can't tell the colors apart.
		const FVector Feet = Game->GetFeet(Player);
		if (Feet.Z > -100.0)
		{
			const FVector Head = Project(Feet + FVector(0.0, 0.0, MarkerHeight), false);
			DrawCentered(FString::Printf(TEXT("P%d"), Player + 1), Head.Y, Head.X, Color);
		}
	}
	if (State.won_by > 0)
	{
		const int32 Champion = static_cast<int32>(State.won_by) - 1;
		DrawCentered(FString::Printf(TEXT("P%d wins the match!"), Champion + 1), 70.0f, Middle, TextColor(Champion));
		if (State.reset == 0)
		{
			DrawCentered(TEXT("Belly button for a rematch"), 120.0f, Middle);
			for (int32 Player = 0; Player < Players; ++Player)
			{
				const bool bReady = (State.ready >> Player & 1u) != 0;
				DrawCentered(bReady ? TEXT("Ready") : TEXT("..."), 165.0f,
					Middle + BetweenScores * (Player - 0.5f * (Players - 1)), TextColor(Player));
			}
		}
	}
	else if (State.countdown > 0)
	{
		DrawCentered(TEXT("Ready?"), 70.0f, Middle);
	}
	else if (State.reset > 0)
	{
		DrawCentered(Winner == INDEX_NONE ? FString(TEXT("Same moment! Again"))
			: FString::Printf(TEXT("P%d wins the round"), Winner + 1), 70.0f, Middle,
			Winner == INDEX_NONE ? FLinearColor::White : TextColor(Winner));
	}
	else
	{
		const sumo::Ring Ring = sumo::RingNow(State, Game->GetRules());
		if (Ring.warns)
		{
			DrawCentered(TEXT("The edge is falling!"), 70.0f, Middle, FLinearColor(1.0f, 0.45f, 0.2f));
		}
		else if (Ring.drop_in > 0)
		{
			// How long the ring stays as it is.
			const uint32 Seconds = (Ring.drop_in + sumo::kTicksPerSecond - 1) / sumo::kTicksPerSecond;
			DrawCentered(FString::Printf(TEXT("%u"), Seconds), 70.0f, Middle);
		}
	}

	float Line = Canvas->ClipY - 130.0f;
	for (int32 Player = 0; Player < static_cast<int32>(sumo::kMostPlayers); ++Player)
	{
		const FString Seat = Game->GetSeatMessage(Player);
		if (!Seat.IsEmpty() && Player == static_cast<int32>(State.players))
		{
			// Two can play without this one, so it stays small.
			DrawText(Seat, TextColor(Player), 24.0f, Canvas->ClipY - 70.0f, GEngine->GetMediumFont());
		}
		else if (!Seat.IsEmpty())
		{
			DrawCentered(Seat, Line, Middle, TextColor(Player));
			Line += 45.0f;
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
