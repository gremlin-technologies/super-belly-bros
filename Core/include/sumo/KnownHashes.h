// Hashes every build must reproduce, plain or inside Unreal. Update them in the same
// change that alters the start state, what players do, or the default tuning.
#pragma once

#include <cstdint>

#include "sumo/Sim.h"

namespace sumo {

// Presses for a scripted match, which depend only on the tick. Two times out of three each
// one goes for the other, so there are hits, and the rest of the time they wander.
constexpr SimInputs ScriptedInputs(std::uint32_t tick) {
    SimInputs inputs;
    for (std::uint32_t player = 0; player < kPlayerCount; ++player) {
        const std::uint32_t held = tick / 19 + player * 13;
        int x = static_cast<int>(held * 71 % 255) - 127;
        int y = static_cast<int>(held * 113 % 255) - 127;
        if (held % 3 != 0) {
            x = player == 0 ? 127 : -127;
            y /= 4;
        }
        inputs[player].move_x = static_cast<std::int8_t>(x);
        inputs[player].move_y = static_cast<std::int8_t>(y);
        inputs[player].buttons = (tick + player * 11) / 26 % 2 == 0 ? SimInput::kBelly : std::uint8_t{0};
    }
    return inputs;
}

constexpr std::uint64_t kStartHash = 231824388138296976ULL;
constexpr std::uint64_t kHundredIdleTicksHash = 14629314312233734636ULL;
// After 600 ticks of ScriptedInputs.
constexpr std::uint64_t kScriptedMatchHash = 11971355382236182152ULL;

}  // namespace sumo
