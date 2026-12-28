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
    // How much of the walking speed is left while charging.
    Fixed charge_walk = Fixed::FromRatio(35, 100);

    // Seconds of holding the button until the charge is full.
    Fixed charge_time = Fixed::FromRatio(7, 10);
    // Meters per second at the start of a launch, for a tap and for a full charge.
    Fixed launch_tap = Fixed::FromRatio(33, 10);
    Fixed launch_full = Fixed::FromRatio(95, 10);
    // Seconds a launch lasts when it hits nothing.
    Fixed launch_time = Fixed::FromRatio(27, 100);
    // Speed lost per second during a launch.
    Fixed launch_drag = Fixed::FromInt(6);
    // A launch bends toward the other wrestler when they are this far to the side of its
    // line or less, per meter of distance along it.
    Fixed aim_width = Fixed::FromRatio(5, 10);
    // How far it bends: 0 is not at all, 1 is straight at them.
    Fixed aim_pull = Fixed::FromRatio(6, 10);
    // Seconds without control after a launch that hit nothing.
    Fixed miss_time = Fixed::FromRatio(25, 100);

    // Speed lost per second while skidding without control.
    Fixed skid_drag = Fixed::FromInt(25);

    // Meters from the middle of a wrestler to the front of the belly.
    Fixed belly_radius = Fixed::FromRatio(75, 100);
    // Bellies that meet slower than this, in meters per second, only push.
    Fixed hit_speed = Fixed::FromRatio(15, 10);
    // How much a speed counts when it comes from walking. A launch counts in full.
    Fixed walk_power = Fixed::FromRatio(4, 10);
    // The pop of a hit in meters per second: the smallest one, plus this much of the
    // speed that counts.
    Fixed smallest_pop = Fixed::FromRatio(18, 10);
    Fixed bounce = Fixed::FromRatio(65, 100);
    // The share of the pop that comes back at whoever brought all the speed. The other one
    // gets this much more than all of it.
    Fixed recoil = Fixed::FromRatio(25, 100);
    // Seconds without control per meter per second of knock.
    Fixed stun = Fixed::FromRatio(4, 100);
    // Every hit adds wobble, and wobble multiplies the next knock by 1 + wobble.
    Fixed wobble_gain = Fixed::FromRatio(12, 1000);
    Fixed wobble_fade = Fixed::FromRatio(3, 100);
    Fixed wobble_most = Fixed::FromRatio(15, 10);
    // Both freeze for this many ticks, from the lightest hit to a full launch.
    Fixed pause_least = Fixed::FromInt(3);
    Fixed pause_most = Fixed::FromInt(11);
    // A launch this fresh, in ticks, that meets an older one is a perfect bump.
    Fixed bump_window = Fixed::FromInt(5);
    // The share of the pop for whoever timed it, and for the other one.
    Fixed bump_keep = Fixed::FromRatio(1, 10);
    Fixed bump_return = Fixed::FromRatio(15, 10);

    // Meters from the middle to the rope.
    Fixed ring_radius = Fixed::FromRatio(455, 100);
};

// Shows every tuning value with its name in the files. A new value goes in here and in
// Tuning/default.json. Tests fail when either is missing.
template <typename Tuning, typename Visitor>
constexpr void VisitTuning(Tuning& tuning, Visitor&& visit) {
    visit("walk_speed", tuning.walk_speed);
    visit("grip", tuning.grip);
    visit("charge_walk", tuning.charge_walk);
    visit("charge_time", tuning.charge_time);
    visit("launch_tap", tuning.launch_tap);
    visit("launch_full", tuning.launch_full);
    visit("launch_time", tuning.launch_time);
    visit("launch_drag", tuning.launch_drag);
    visit("aim_width", tuning.aim_width);
    visit("aim_pull", tuning.aim_pull);
    visit("miss_time", tuning.miss_time);
    visit("skid_drag", tuning.skid_drag);
    visit("belly_radius", tuning.belly_radius);
    visit("hit_speed", tuning.hit_speed);
    visit("walk_power", tuning.walk_power);
    visit("smallest_pop", tuning.smallest_pop);
    visit("bounce", tuning.bounce);
    visit("recoil", tuning.recoil);
    visit("stun", tuning.stun);
    visit("wobble_gain", tuning.wobble_gain);
    visit("wobble_fade", tuning.wobble_fade);
    visit("wobble_most", tuning.wobble_most);
    visit("pause_least", tuning.pause_least);
    visit("pause_most", tuning.pause_most);
    visit("bump_window", tuning.bump_window);
    visit("bump_keep", tuning.bump_keep);
    visit("bump_return", tuning.bump_return);
    visit("ring_radius", tuning.ring_radius);
}

// Durations are counted in ticks. Every field is 4 bytes, so there is no padding to hash.
struct Wrestler {
    Vec2 position;
    Vec2 velocity;
    // Ticks the button has been held, up to a full charge. 0 is not charging.
    std::uint32_t charge = 0;
    // Counts up from 1 on the tick of a launch. 0 is not launched.
    std::uint32_t launch = 0;
    // Ticks left without control, after a miss or a hit.
    std::uint32_t recover = 0;
    // How shaky they are from the hits so far. 0 is steady.
    Fixed wobble;
};

struct SimState {
    std::uint32_t tick = 0;
    // Ticks left of the freeze after a hit. Nothing else moves until it's over.
    std::uint32_t pause = 0;
    std::array<Wrestler, kPlayerCount> wrestlers;
};

// Shows every field of a state to the visitor, always in the same order. Hashing uses
// it, so a new field goes in here too. A test fails when one is missing.
template <typename State, typename Visitor>
constexpr void VisitFields(State& state, Visitor&& visit) {
    visit(state.tick);
    visit(state.pause);
    for (auto& wrestler : state.wrestlers) {
        visit(wrestler.position.x);
        visit(wrestler.position.y);
        visit(wrestler.velocity.x);
        visit(wrestler.velocity.y);
        visit(wrestler.charge);
        visit(wrestler.launch);
        visit(wrestler.recover);
        visit(wrestler.wobble);
    }
}

// Something that happened in a tick, for whoever draws and plays sounds. The match never
// reads these back.
struct SimEvent {
    enum class Type : std::uint8_t {
        kChargeStarted,
        // strength is the charge, from 0 for a tap to 1 when full.
        kLaunched,
        kMissed,
        // player drove the hit, position is where the bellies met and direction is the way
        // it went. strength is 1 for a full launch into a standing wrestler, and can be
        // more when both launch.
        kBellyHit,
        // Comes with kBellyHit. player is the one who timed it.
        kPerfectBump,
    };
    Type type = Type::kChargeStarted;
    std::uint8_t player = 0;
    Fixed strength;
    Vec2 position;
    Vec2 direction;
};

// The events of one tick, in a fixed amount of memory.
class EventList {
public:
    static constexpr std::size_t kMost = 8;

    void Add(const SimEvent& event) {
        if (count_ < kMost) {
            events_[count_++] = event;
        }
    }
    const SimEvent* begin() const { return events_.data(); }
    const SimEvent* end() const { return events_.data() + count_; }
    std::size_t size() const { return count_; }

private:
    std::array<SimEvent, kMost> events_;
    std::size_t count_ = 0;
};

// How full a charge is, from 0 to 1.
SUMO_API Fixed ChargeShare(const Wrestler& wrestler, const SimTuning& tuning);

// Both wrestlers on their marks, facing each other along x.
SUMO_API SimState StartState();

// Adds what happened to events, if there is a list. That never changes the result.
SUMO_API SimState Step(const SimState& state, const SimInputs& inputs, const SimTuning& tuning,
                       EventList* events = nullptr);

// The same state gives the same number on every machine.
SUMO_API std::uint64_t HashState(const SimState& state);

}  // namespace sumo
