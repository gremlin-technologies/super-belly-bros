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
    explicit LocalMatch(const SimTuning& tuning = {}, std::uint32_t players = 2)
        : tuning_(tuning), previous_(StartState(players)), current_(previous_) {}

    // Moves on by one frame. inputs_for(tick) gives everyone's presses for the tick about to
    // run, and on_event(event) hears what happened in it. Returns how many ticks
    // ran.
    template <typename InputSource, typename Listener>
    int Advance(std::int64_t nanoseconds, InputSource&& inputs_for, Listener&& on_event) {
        clock_.Add(nanoseconds);
        int ticks = 0;
        for (; clock_.HasTick(); ++ticks) {
            clock_.TakeTick();
            previous_ = current_;
            EventList events;
            current_ = Step(current_, inputs_for(current_.tick), tuning_, &events);
            if (previous_.reset > 0 && current_.reset == 0) {
                // A new round. They stand on their marks at once, and don't fly there.
                previous_ = current_;
            }
            for (const SimEvent& event : events) {
                on_event(event);
            }
        }
        return ticks;
    }
    template <typename InputSource>
    int Advance(std::int64_t nanoseconds, InputSource&& inputs_for) {
        return Advance(nanoseconds, inputs_for, [](const SimEvent&) {});
    }

    // Counts from the next tick on.
    void SetTuning(const SimTuning& tuning) { tuning_ = tuning; }

    // Back to the first round with this many players, and no score.
    void Restart(std::uint32_t players = 2) { previous_ = current_ = StartState(players); }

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
    SimState previous_;
    SimState current_;
};

}  // namespace sumo
