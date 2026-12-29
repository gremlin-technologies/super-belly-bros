// Hashes every build must reproduce, plain or inside Unreal. Update them in the same
// change that alters the start state, what players do, or the default tuning.
#pragma once

#include <cstdint>

#include "sumo/Sim.h"

namespace sumo {

// Presses for a scripted match, which depend only on the tick. Two times out of three each
// one goes for the other side, so there are hits, and the rest of the time they wander.
constexpr SimInputs ScriptedInputs(std::uint32_t tick) {
    SimInputs inputs;
    for (std::uint32_t player = 0; player < kMostPlayers; ++player) {
        const std::uint32_t held = tick / 19 + player * 13;
        int x = static_cast<int>(held * 71 % 255) - 127;
        int y = static_cast<int>(held * 113 % 255) - 127;
        if (held % 3 != 0) {
            x = player % 2 == 0 ? 127 : -127;
            y /= 4;
        }
        inputs[player].move_x = static_cast<std::int8_t>(x);
        inputs[player].move_y = static_cast<std::int8_t>(y);
        inputs[player].buttons = (tick + player * 11) / 26 % 2 == 0 ? SimInput::kBelly : std::uint8_t{0};
    }
    return inputs;
}

// The same with taps on the guard button too, each of them for a few ticks.
constexpr SimInputs GuardedInputs(std::uint32_t tick) {
    SimInputs inputs = ScriptedInputs(tick);
    for (std::uint32_t player = 0; player < kMostPlayers; ++player) {
        const std::uint32_t since = tick + player * 17;
        if (since % 47 < 4) {
            inputs[player].buttons |= SimInput::kGuard;
            if (since / 47 % 2 == 0) {
                inputs[player].move_x = inputs[player].move_y = 0;
            }
        }
    }
    return inputs;
}

constexpr std::uint64_t kStartHash = 16738484556431742026ULL;
constexpr std::uint64_t kHundredIdleTicksHash = 10952994302595789258ULL;
// After 600 ticks of ScriptedInputs, with two and with four players.
constexpr std::uint64_t kScriptedMatchHash = 8406325361936041307ULL;
constexpr std::uint64_t kScriptedMatchOfFourHash = 11593732099803425576ULL;

// After 600 ticks of GuardedInputs, with four players.
constexpr std::uint64_t kGuardedMatchHash = 14388690040536852616ULL;

}  // namespace sumo
