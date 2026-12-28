// The match simulation: what a match is made of, and how it moves on by one tick.
//
// Step is a pure function. The same state, inputs and tuning always give the same next
// state, on every machine. Rollback depends on that.
#pragma once

#include <array>
#include <cstdint>

#include "sumo/Fixed.h"
#include "sumo/Vec2.h"

// Unreal sets this so its modules can share these functions. Elsewhere it is empty.
#ifndef SUMO_API
#define SUMO_API
#endif

namespace sumo {

constexpr std::int32_t kTicksPerSecond = 60;
constexpr std::size_t kPlayerCount = 2;

// What one player is pressing in one tick. This is all that crosses the network.
struct SimInput {
    // The stick, from -127 to 127. -128 counts as -127.
    std::int8_t move_x = 0;
    std::int8_t move_y = 0;
    std::uint8_t buttons = 0;

    static constexpr std::uint8_t kBelly = 1U << 0;

    constexpr bool operator==(const SimInput& o) const {
        return move_x == o.move_x && move_y == o.move_y && buttons == o.buttons;
    }
    constexpr bool operator!=(const SimInput& o) const { return !(*this == o); }
};
using SimInputs = std::array<SimInput, kPlayerCount>;

// The values that decide outcomes. The game reads them from Tuning/default.json. The
// numbers here are only a fixed set for tests, so changing the feel never breaks one.
struct SimTuning {
    // Meters per second with the stick held all the way.
    Fixed walk_speed = Fixed::FromRatio(42, 10);
    // How much of the gap to the wanted speed closes per second. Lower slides more. At
    // 60 or more the wanted speed is reached in one tick.
    Fixed grip = Fixed::FromInt(6);
    // Meters from the middle to the rope.
    Fixed ring_radius = Fixed::FromRatio(455, 100);
};

// Shows every tuning value with its name in the files. A new value goes in here and in
// Tuning/default.json. Tests fail when either is missing.
template <typename Tuning, typename Visitor>
constexpr void VisitTuning(Tuning& tuning, Visitor&& visit) {
    visit("walk_speed", tuning.walk_speed);
    visit("grip", tuning.grip);
    visit("ring_radius", tuning.ring_radius);
}

struct Wrestler {
    Vec2 position;
    Vec2 velocity;
};

struct SimState {
    std::uint32_t tick = 0;
    std::array<Wrestler, kPlayerCount> wrestlers;
};

// Shows every field of a state to the visitor, always in the same order. Hashing uses
// it, so a new field goes in here too. A test fails when one is missing.
template <typename State, typename Visitor>
constexpr void VisitFields(State& state, Visitor&& visit) {
    visit(state.tick);
    for (auto& wrestler : state.wrestlers) {
        visit(wrestler.position.x);
        visit(wrestler.position.y);
        visit(wrestler.velocity.x);
        visit(wrestler.velocity.y);
    }
}

// Both wrestlers on their marks, facing each other along x.
SUMO_API SimState StartState();

SUMO_API SimState Step(const SimState& state, const SimInputs& inputs, const SimTuning& tuning);

// The same state gives the same number on every machine.
SUMO_API std::uint64_t HashState(const SimState& state);

}  // namespace sumo
