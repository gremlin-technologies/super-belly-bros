// Short ways to set up and run a match in a test.
#pragma once

#include <utility>
#include <vector>

#include "sumo/Sim.h"

constexpr sumo::Fixed kSmall = sumo::Fixed::FromRatio(1, 100);

inline sumo::SimInput Stick(int x, int y, bool belly = false) {
    sumo::SimInput input;
    input.move_x = static_cast<std::int8_t>(x);
    input.move_y = static_cast<std::int8_t>(y);
    input.buttons = belly ? sumo::SimInput::kBelly : std::uint8_t{0};
    return input;
}

inline sumo::SimState Run(sumo::SimState state, const sumo::SimInputs& inputs, int ticks,
                          const sumo::SimTuning& tuning = {}, std::vector<sumo::SimEvent>* seen = nullptr) {
    for (int i = 0; i < ticks; ++i) {
        sumo::EventList events;
        state = Step(state, inputs, tuning, &events);
        if (seen != nullptr) {
            seen->insert(seen->end(), events.begin(), events.end());
        }
    }
    return state;
}

// A ring too big to matter.
inline sumo::SimTuning OpenGround() {
    sumo::SimTuning tuning;
    tuning.ring_radius = sumo::Fixed::FromInt(1000);
    return tuning;
}

// Red on the mark, and blue too far away to matter.
inline sumo::SimState RedAlone() {
    sumo::SimState state = sumo::StartState();
    state.wrestlers[1].position = {sumo::Fixed(), sumo::Fixed::FromInt(-900)};
    return state;
}

inline sumo::Fixed Speed(const sumo::Wrestler& wrestler) { return Length(wrestler.velocity); }
