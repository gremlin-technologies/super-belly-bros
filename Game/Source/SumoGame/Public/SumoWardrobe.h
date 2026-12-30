#pragma once

#include "CoreMinimal.h"
#include "SumoLook.h"
#include "SumoPlace.h"

struct FSumoCameraPose;
struct FSumoPose;

// Where everyone picks what their wrestler looks like, all at once, each with their own controller.
// Looks belong to a device, so they stay when someone moves up a seat, and are there again the next
// time the game starts.
class SUMOGAME_API FSumoWardrobe
{
public:
	// Someone sat down. They get what they wore the last time, or the look of their seat.
	void Enter(int32 Device, int32 Seat);
	// This device goes on with the wrestler of another one.
	void TakeOver(int32 Device, int32 From);
	// Down goes to the next line, and right to the next choice on it. True when the look changed. The
	// last line is the arena, and that's the same one for everybody.
	bool Move(int32 Device, int32 Right, int32 Down);
	// A bit of everything.
	void Shuffle(int32 Device);
	void Save(int32 Device) const;

	const FSumoLook& LookOf(int32 Device) const;
	// ESumoPick::Count is the line of the arena.
	ESumoPick LineOf(int32 Device) const;
	ESumoPlace GetPlace() const { return Place; }
	// The one from the last time the game ran.
	void LoadPlace();

	// How a look is written down, and back. Anything that isn't a look leaves it as it is.
	static FString ToText(const FSumoLook& Look);
	static bool FromText(const FString& Text, FSumoLook& Look);

	// Everyone stands in a row, in the middle of a quarter of the screen each, and the camera comes
	// close. There's room under them for the lists.
	static FSumoPose Spot(int32 Seat);
	static FSumoCameraPose Camera(double Aspect);

private:
	struct FPerson
	{
		FSumoLook Look;
		ESumoPick Line = ESumoPick::Head;
	};

	TMap<int32, FPerson> People;
	ESumoPlace Place = ESumoPlace::Hall;
};
