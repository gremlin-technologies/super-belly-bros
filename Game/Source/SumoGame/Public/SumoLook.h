#pragma once

#include "CoreMinimal.h"

// What a player can pick for their wrestler.
enum class ESumoPick : uint8
{
	Head,
	Body,
	Shoes,
	Skin,
	Hair,
	Dance,
	Count,
};

// How a wrestler celebrates.
enum class ESumoDance : uint8
{
	// Fists up, one after the other.
	Pump,
	// Drums on the belly.
	Drum,
	// Flaps and pecks.
	Chicken,
	// From side to side, elbows out.
	Twist,
	Count,
};

// What one wrestler looks like. It's only for show: the match doesn't know about it, and every
// head goes with every body and all shoes. The clothes always have the player's color.
struct SUMOGAME_API FSumoLook
{
	static constexpr int32 PickCount = static_cast<int32>(ESumoPick::Count);

	int32 Picks[PickCount] = {};

	int32 Get(ESumoPick Pick) const { return Picks[static_cast<int32>(Pick)]; }
	// The next one for 1, the one before for -1, around the end.
	void Change(ESumoPick Pick, int32 By);
	FLinearColor GetSkin() const;
	FLinearColor GetHair() const;
	bool operator==(const FSumoLook& Other) const;
	// How thick the clothes are on the belly, and around the elbows, in centimeters.
	double GetClothes() const;
	double GetSleeves() const;
	ESumoDance GetDance() const { return static_cast<ESumoDance>(Get(ESumoPick::Dance)); }

	// How the player in this seat looks until they pick something.
	static FSumoLook Starting(int32 Seat);
	static int32 CountOf(ESumoPick Pick);
	// What it's called on the screen, like "Tutu". Colors have a number.
	static FString NameOf(ESumoPick Pick, int32 Choice);
	static FString TitleOf(ESumoPick Pick);
	// What it's called in a file. It never changes.
	static FString IdOf(ESumoPick Pick, int32 Choice);
	// Only heads, bodies and shoes have a model.
	static FString ModelPath(ESumoPick Pick, int32 Choice);
};
