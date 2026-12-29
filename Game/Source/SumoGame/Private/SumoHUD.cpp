#include "SumoHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "SumoGameMode.h"
#include "SumoScreen.h"

#include "sumo/Sim.h"

namespace
{
// In centimeters, over the top of a wrestler's head.
constexpr double MarkerHeight = 340.0;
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

	for (int32 Player = 0; Player < static_cast<int32>(State.players); ++Player)
	{
		// A name over each head, for anyone who can't tell the colors apart.
		const FVector Feet = Game->GetFeet(Player);
		if (Feet.Z > -100.0)
		{
			const FVector Head = Project(Feet + FVector(0.0, 0.0, MarkerHeight), false);
			const bool bSuper = sumo::HasSuper(State.wrestlers[Player], Game->GetRules());
			const FString Name = FString::Printf(TEXT("P%d%s"), Player + 1, bSuper ? TEXT(" !!!") : TEXT(""));
			DrawCentered(Name, Head.Y, Head.X, FSumoScreen::TextColor(Player));
		}
	}

#if !UE_BUILD_SHIPPING
	DrawText(FString::Printf(TEXT("Feel: %s   F2 next   F1 sliders"), *Game->GetPresetName()), FLinearColor::White, 24.0f,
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
	// The same share of the picture on every screen.
	const float Scale = 2.0f * Canvas->ClipY / 720.0f;
	UFont* Font = GEngine->GetLargeFont();
	float Width = 0.0f;
	float Height = 0.0f;
	GetTextSize(Text, Width, Height, Font, Scale);
	DrawText(Text, Color, Middle - 0.5f * Width, Top, Font, Scale);
}
