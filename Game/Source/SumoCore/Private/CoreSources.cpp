// Every source file in /Core/src goes here, so Unreal builds the same code the plain
// tests do. A test in /Core fails when one is missing.
// Unreal's platform header comes first: SUMO_API stands for a name it defines.
#include "HAL/Platform.h"

#include "../../../../Core/src/Sim.cpp"
