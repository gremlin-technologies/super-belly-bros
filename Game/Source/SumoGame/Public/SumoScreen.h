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
		// Their button, or whether they want a rematch.
		FString Below;
		FLinearColor Color = FLinearColor::White;
	};

	// At the top, one for each player.
	FChip Chips[sumo::kMostPlayers];
	FString Title;
	FString Subtitle;
	// The one thing that matters now, and a smaller line under it.
	FString Banner;
	FString BelowBanner;
	FLinearColor BannerColor = FLinearColor::White;
	// Seconds until the ring starts to shrink.
	FString Clock;
	// At the bottom.
	FString Hint;
	// The pause menu, or nothing when the game isn't paused.
	TArray<FString> Choices;
	int32 Chosen = 0;

	static FSumoScreen Describe(const sumo::Session& Session, const sumo::SimState& State, const sumo::SimTuning& Rules);
	// What the belly button is called on a device.
	static FString ButtonName(int32 Device);
	static FLinearColor TextColor(int32 Player);
};
