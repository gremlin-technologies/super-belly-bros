#pragma once

#include "CoreMinimal.h"

#include "sumo/Sim.h"

class APlayerController;

// Turns keys and sticks into what the core understands. Until SUMO-14 hands out devices,
// both players share one keyboard, and the first controller also moves the left wrestler:
//   left:  W A S D, belly on Space. Or the left stick, belly on the bottom face button.
//   right: the arrow keys, belly on Right Ctrl.
namespace SumoControls
{
// Right and Up go from -1 to 1, as seen on the screen.
SUMOGAME_API sumo::SimInput FromStick(double Right, double Up, bool bBelly);

SUMOGAME_API sumo::SimInputs Read(const APlayerController& Player);
}
