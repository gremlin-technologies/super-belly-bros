#pragma once

#include "CoreMinimal.h"

// Every sound in the game, made from sines and noise. One channel, 16 bits, 44,100 a second.
// Volume and boing go from 0 to 1, and pitch is a multiplier.
namespace SumoSynth
{
constexpr int32 SampleRate = 44100;

// strength is 1 for a full launch into someone who stands still. The sound goes from a pat,
// over a thud, to a deep boom.
SUMOGAME_API TArray<int16> Hit(double Strength, double Volume, double Pitch, double Boing);
// A rubbery creak that climbs while the belly swells, as long as a full charge takes.
SUMOGAME_API TArray<int16> Charge(double Seconds, double Volume, double Pitch);
SUMOGAME_API TArray<int16> Launch(double Strength, double Volume, double Pitch);
// A slide whistle going down.
SUMOGAME_API TArray<int16> Fall(double Volume, double Pitch);
// Two quick notes up: saved, or a perfect bump.
SUMOGAME_API TArray<int16> Chirp(double Volume, double Pitch);
}
