// Turns real time into ticks of 1/60 second, exactly.
#pragma once

#include <cstdint>

#include "sumo/Fixed.h"
#include "sumo/Sim.h"

namespace sumo {

class TickClock {
public:
    // After a long stall the match runs slow for a moment instead of trying to catch up.
    static constexpr int kMostTicksWaiting = 8;

    void Add(std::int64_t nanoseconds) {
        const std::int64_t most = kSecond * kMostTicksWaiting;
        const std::int64_t longest = most / kTicksPerSecond;
        const std::int64_t frame =
            nanoseconds < 0 ? 0 : (nanoseconds > longest ? longest : nanoseconds);
        // Counted in 1/60 nanoseconds, so a tick is a whole number and nothing is lost.
        waiting_ += frame * kTicksPerSecond;
        waiting_ = waiting_ > most ? most : waiting_;
    }

    bool HasTick() const { return waiting_ >= kSecond; }
    void TakeTick() { waiting_ -= kSecond; }

    // How far the next tick has come, from 0 to 1.
    Fixed Progress() const {
        return HasTick() ? Fixed::FromInt(1)
                         : Fixed::FromRaw(waiting_ * Fixed::kOneRaw / kSecond);
    }

private:
    static constexpr std::int64_t kSecond = 1000000000;

    std::int64_t waiting_ = 0;
};

// Where to draw something between two ticks.
constexpr Vec2 Blend(Vec2 from, Vec2 to, Fixed progress) { return from + (to - from) * progress; }

}  // namespace sumo
