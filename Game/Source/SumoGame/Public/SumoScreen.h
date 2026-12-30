#pragma once

#include "CoreMinimal.h"
#include "SumoLook.h"

#include "sumo/Session.h"
#include "sumo/Sim.h"

class FSumoWardrobe;
struct FSumoCameraPose;

// What the screen says right now, worked out from the session and the match. SSumoScreens draws it.
struct SUMOGAME_API FSumoScreen
{
	// A little burst for each perfect block, dodge or bump that a mega belly needs.
	struct FBursts
	{
		// How full each one is, from 0 to 1.
		TArray<float, TInlineAllocator<8>> Full;
		// A mega belly is on, and these run out with it.
		bool bMega = false;
		// Instead of a row, when that would be too long.
		FString Count;

		// How many are earned.
		int32 Earned() const;
	};
	struct FChip
	{
		bool bShow = false;
		FString Name;
		// The rounds they won and how many win the match. A round without a match has no goal, and
		// then the score is a number.
		int32 Wins = 0;
		int32 Goal = 0;
		FString Score;
		// Their perfect blocks, dodges and bumps.
		FBursts Bursts;
		// Their buttons, or whether they want a rematch.
		FString Below;
		FLinearColor Color = FLinearColor::White;
	};

	// One of the things a player picks: "Shoes", "Flippers". The last one is the arena.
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

	// What floats over a wrestler's head: their name, or their bursts for a moment after a perfect one.
	struct FTag
	{
		bool bShow = false;
		FString Name;
		FLinearColor Color = FLinearColor::White;
		FBursts Bursts;
		// Its middle, on a screen of 1920 by 1080.
		FVector2f Spot = FVector2f::ZeroVector;
	};

	FTag Tags[sumo::kMostPlayers];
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
	// Whether that is any moment now.
	bool bClockHot = false;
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
	// Puts a tag over someone's head, and none when they're down: out, and not on the bench.
	// Aspect is the width of the picture over its height.
	void AddTag(int32 Player, const sumo::SimState& State, const sumo::SimTuning& Rules, const FVector& Feet,
		bool bDown, const FSumoCameraPose& Camera, double Aspect);
	// Where a point in the world is on a screen of 1920 by 1080 in the middle of the picture, as big as
	// fits. False when it is behind the camera.
	static bool Project(const FVector& Point, const FSumoCameraPose& Camera, double Aspect, FVector2f& Spot);
	// What the belly button is called on a device.
	static FString ButtonName(int32 Device);
	// The same for the one that opens the menu, and leaves.
	static FString MenuName(int32 Device);
	// The same for the one that blocks and dodges.
	static FString GuardName(int32 Device);
	static FLinearColor TextColor(int32 Player);
};
