// Runs a match on one machine, in real time.
//
// The number and content of the ticks never depend on the frame rate. Only what is
// drawn between two ticks does.
#pragma once

#include <cstdint>

#include "sumo/Sim.h"
#include "sumo/TickClock.h"

namespace sumo {

class LocalMatch {
public:
    explicit LocalMatch(const SimTuning& tuning = {}) : tuning_(tuning) {}

    // Moves on by one frame. inputs_for(tick) gives both players' presses for the tick
    // about to run. Returns how many ticks ran.
    template <typename InputSource>
    int Advance(std::int64_t nanoseconds, InputSource&& inputs_for) {
        clock_.Add(nanoseconds);
        int ticks = 0;
        for (; clock_.HasTick(); ++ticks) {
            clock_.TakeTick();
            previous_ = current_;
            current_ = Step(current_, inputs_for(current_.tick), tuning_);
        }
        return ticks;
    }

    // Counts from the next tick on.
    void SetTuning(const SimTuning& tuning) { tuning_ = tuning; }

    // Back to the first round, with no score.
    void Restart() { previous_ = current_ = StartState(); }

    const SimState& Current() const { return current_; }

    // Where to draw a wrestler now: between the last two ticks, so motion is smooth at
    // any frame rate. This is up to one tick behind the match.
    Vec2 ShownPosition(std::size_t player) const {
        return Blend(previous_.wrestlers[player].position, current_.wrestlers[player].position,
                     clock_.Progress());
    }

private:
    SimTuning tuning_;
    TickClock clock_;
    SimState previous_ = StartState();
    SimState current_ = StartState();
};

}  // namespace sumo
