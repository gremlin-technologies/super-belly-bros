#pragma once

#include "CoreMinimal.h"
#include "SumoLook.h"

#include "sumo/Session.h"
#include "sumo/Sim.h"

class FSumoWardrobe;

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

	// One of the things a player picks: "Shoes", "Flippers".
	struct FLine
	{
		FString Title;
		FString Choice;
		// The color itself, for skin and hair.
		FLinearColor Swatch = FLinearColor::White;
		bool bSwatch = false;
		bool bChosen = false;
	};
	// What stands under a wrestler while everyone dresses.
	struct FColumn
	{
		bool bShow = false;
		FString Name;
		FLinearColor Color = FLinearColor::White;
		TArray<FLine> Lines;
		// The buttons, or how to join.
		FString Below;
	};

	// One for each seat, while someone dresses.
	FColumn Columns[sumo::kMostPlayers];
	FString Heading;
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

	static FSumoScreen Describe(const sumo::Session& Session, const sumo::SimState& State, const sumo::SimTuning& Rules,
		const FSumoWardrobe* Wardrobe = nullptr);
	// The name over a wrestler's head, or a word for a perfect block or dodge.
	static FString OverTheHead(int32 Player, const sumo::Wrestler& Wrestler);
	// What the belly button is called on a device.
	static FString ButtonName(int32 Device);
	// The same for the one that opens the menu, and leaves.
	static FString MenuName(int32 Device);
	// The same for the one that blocks and dodges.
	static FString GuardName(int32 Device);
	static FLinearColor TextColor(int32 Player);
};
