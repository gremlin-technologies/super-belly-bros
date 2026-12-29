#pragma once

#include "CoreMinimal.h"

#include "sumo/Session.h"
#include "sumo/Sim.h"

// What the screen says right now, worked out from the session and the match. SSumoScreens draws it.
struct SUMOGAME_API FSumoScreen
{
	struct FChip
	{
		bool bShow = false;
		FString Name;
		// The rounds they won, during a match.
		FString Score;
		// Their buttons, how far they are from ridiculous mode, or whether they want a rematch.
		FString Below;
		FLinearColor Color = FLinearColor::White;
	};

	// In the corners at the top, one for each player.
	FChip Chips[sumo::kMostPlayers];
	FString Title;
	FString Subtitle;
	// The one thing that matters now, and a smaller line under it.
	FString Banner;
	FString BelowBanner;
	FLinearColor BannerColor = FLinearColor::White;
	// The time until the next part of the ring drops.
	FString Clock;
	// At the bottom.
	FString Hint;
	// The pause menu, or nothing when the game isn't paused.
	TArray<FString> Choices;
	int32 Chosen = 0;

	int32 PlayersShown() const;
	// The first half of the players has the left corner and the rest the right one. The middle
	// belongs to whoever is on the bench.
	bool IsOnTheLeft(int32 Player) const;

	static FSumoScreen Describe(const sumo::Session& Session, const sumo::SimState& State, const sumo::SimTuning& Rules);
	// The name over a wrestler's head, or a word for a perfect block or dodge.
	static FString OverTheHead(int32 Player, const sumo::Wrestler& Wrestler);
	// What the belly button is called on a device.
	static FString ButtonName(int32 Device);
	// The same for the one that blocks and dodges.
	static FString GuardName(int32 Device);
	static FLinearColor TextColor(int32 Player);
};
