// Runs a match in real time: turns frames of any length into ticks of 1/60 second.
//
// The number and content of the ticks never depend on the frame rate. Only what is
// drawn between two ticks does.
#pragma once

#include <cstdint>

#include "sumo/Fixed.h"
#include "sumo/Sim.h"

namespace sumo {

class LocalMatch {
public:
    // After a long stall the match runs slow for a moment instead of trying to catch up.
    static constexpr int kMostTicksPerFrame = 8;

    explicit LocalMatch(const SimTuning& tuning = {}) : tuning_(tuning) {}

    // Moves on by one frame. inputs_for(tick) gives both players' presses for the tick
    // about to run. Returns how many ticks ran.
    template <typename InputSource>
    int Advance(std::int64_t nanoseconds, InputSource&& inputs_for) {
        const std::int64_t longest_frame = kSecond * kMostTicksPerFrame / kTicksPerSecond;
        const std::int64_t frame =
            nanoseconds < 0 ? 0 : (nanoseconds > longest_frame ? longest_frame : nanoseconds);
        // Counted in 1/60 nanoseconds, so a tick is a whole number and nothing is lost.
        waiting_ += frame * kTicksPerSecond;
        int ticks = 0;
        while (waiting_ >= kSecond) {
            waiting_ -= kSecond;
            previous_ = current_;
            current_ = Step(current_, inputs_for(current_.tick), tuning_);
            ++ticks;
        }
        return ticks;
    }

    const SimState& Current() const { return current_; }

    // Where to draw a wrestler now: between the last two ticks, so motion is smooth at
    // any frame rate. This is up to one tick behind the match.
    Vec2 ShownPosition(std::size_t player) const {
        const Vec2 from = previous_.wrestlers[player].position;
        const Vec2 to = current_.wrestlers[player].position;
        const Fixed progress = Fixed::FromRaw(waiting_ * Fixed::kOneRaw / kSecond);
        return from + (to - from) * progress;
    }

private:
    static constexpr std::int64_t kSecond = 1000000000;

    SimTuning tuning_;
    SimState previous_ = StartState();
    SimState current_ = StartState();
    std::int64_t waiting_ = 0;
};

}  // namespace sumo
