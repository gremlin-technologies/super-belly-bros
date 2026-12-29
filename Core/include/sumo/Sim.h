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
// How many wrestlers a match can have. It always has at least two.
constexpr std::size_t kMostPlayers = 4;

// What one player is pressing in one tick. This is all that crosses the network.
struct SimInput {
    // The stick, from -127 to 127. -128 counts as -127.
    std::int8_t move_x = 0;
    std::int8_t move_y = 0;
    std::uint8_t buttons = 0;

    static constexpr std::uint8_t kBelly = 1U << 0;
    static constexpr std::uint8_t kGuard = 1U << 1;

    constexpr bool operator==(const SimInput& o) const {
        return move_x == o.move_x && move_y == o.move_y && buttons == o.buttons;
    }
    constexpr bool operator!=(const SimInput& o) const { return !(*this == o); }
};
// One for each player. The ones past the number in the match count for nothing.
using SimInputs = std::array<SimInput, kMostPlayers>;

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
    // Damage for each meter per second of a knock that isn't their own doing, before the damage
    // they already have makes it bigger. Damage of 1 is 100%, and makes the next knock twice as fast.
    Fixed damage_gain = Fixed::FromRatio(12, 1000);
    Fixed damage_most = Fixed::FromRatio(15, 10);
    // Both freeze for this many ticks, from the lightest hit to a full launch.
    Fixed pause_least = Fixed::FromInt(3);
    Fixed pause_most = Fixed::FromInt(11);
    // A launch this fresh, in ticks, that meets an older one is a perfect bump.
    Fixed bump_window = Fixed::FromInt(5);
    // The share of the pop for whoever timed it, and for the other one.
    Fixed bump_keep = Fixed::FromRatio(1, 10);
    Fixed bump_return = Fixed::FromRatio(15, 10);

    // A tap of the guard button without the stick blocks for this many seconds. With 0 it does
    // nothing.
    Fixed block_time = Fixed::FromRatio(30, 100);
    // With the stick it is a step that way, for this many seconds at this speed. Launches go
    // past whoever is in one. With 0 seconds there is no step.
    Fixed step_time = Fixed::FromRatio(20, 100);
    Fixed step_speed = Fixed::FromInt(8);
    // Meters around whoever steps in which a launch counts as gone past.
    Fixed step_reach = Fixed::FromRatio(3, 10);
    // A step at someone close enough to launch at them is a block instead, because people walk
    // that way when it happens. 1 is dead on, 0.7 within 45 degrees, and over 1 never.
    Fixed block_aim = Fixed::FromRatio(7, 10);
    // A tap at most this many seconds before the launch lands is perfect.
    Fixed perfect_time = Fixed::FromRatio(13, 100);
    // Seconds without control after a block or a step that no launch came for.
    Fixed open_time = Fixed::FromRatio(25, 100);
    // The share of the pop for whoever blocks it, and for the launcher.
    Fixed block_keep = Fixed::FromRatio(20, 100);
    Fixed block_return = Fixed::FromRatio(90, 100);
    // The share for the launcher after a perfect block. The blocker gets nothing.
    Fixed perfect_return = Fixed::FromRatio(150, 100);
    // After a perfect block or dodge the belly fills at once when they press it within this many
    // seconds. With 0 it never does.
    Fixed counter_time = Fixed::FromRatio(6, 10);
    // After a perfect dodge the launcher stumbles on: this many seconds more without control,
    // with this much of the drag of a skid.
    Fixed stumble_time = Fixed::FromRatio(50, 100);
    Fixed stumble_drag = Fixed::FromRatio(5, 10);

    // Perfect blocks, dodges and bumps that earn mega belly. With 0 nobody ever gets it.
    Fixed perfects_needed = Fixed();
    // How long it lasts, in seconds from their first launch. The time stands still in a hit
    // pause, and a new round ends it.
    Fixed mega_time = Fixed::FromInt(6);
    // How much further a launch in it sends them, and how much faster it goes.
    Fixed mega_power = Fixed::FromRatio(25, 10);
    Fixed mega_speed = Fixed::FromRatio(12, 10);
    // How many times as big it makes them, and the seconds it takes to grow or shrink.
    Fixed mega_size = Fixed::FromRatio(13, 10);
    Fixed mega_grow = Fixed::FromRatio(25, 100);

    // Meters from the middle to the rope with two players.
    Fixed ring_radius = Fixed::FromRatio(455, 100);
    // Meters added for the third player, and again for the fourth.
    Fixed ring_extra = Fixed::FromRatio(5, 10);
    // Crossing the rope slower than this, in meters per second, is a teeter. Faster is out.
    Fixed teeter_speed = Fixed::FromRatio(45, 10);
    // Seconds before a teeter ends in a fall.
    Fixed teeter_time = Fixed::FromRatio(6, 10);
    // Seconds of steering back in that save you, for the slowest and fastest teeter.
    Fixed save_least = Fixed::FromRatio(1, 10);
    Fixed save_most = Fixed::FromRatio(45, 100);
    // Seconds from a ring-out to the next round.
    Fixed reset_time = Fixed::FromRatio(15, 10);
    // Seconds until the outer edge of the ring first drops, with two players. 0 is never.
    Fixed shrink_after = Fixed();
    // Seconds added for the third player, and again for the fourth.
    Fixed shrink_extra = Fixed::FromInt(5);
    // Seconds between drops, and how many of those the edge gives a warning.
    Fixed shrink_every = Fixed::FromInt(3);
    Fixed shrink_warning = Fixed::FromRatio(15, 10);
    // Meters that go in one drop, and the radius that always stays. Two middles can't both
    // fit when that is less than a belly, so every round ends.
    Fixed shrink_step = Fixed::FromRatio(6, 10);
    Fixed shrink_least = Fixed::FromRatio(6, 10);
    // Seconds everyone stands still on their marks before a round.
    Fixed countdown_time = Fixed();
    // Seconds more before the first round of a match.
    Fixed countdown_first = Fixed();
    // Rounds that win the match for two players, and for three or four. With 0 the rounds
    // just go on.
    Fixed wins_for_two = Fixed();
    Fixed wins_for_more = Fixed();
};

// Shows every tuning value with its name in the files. A new value goes in here and in
// Tuning/default.json. Tests fail when either is missing.
template <typename Tuning, typename Visitor>
constexpr auto VisitTuning(Tuning& tuning, Visitor&& visit) -> decltype(tuning.walk_speed, void()) {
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
    visit("damage_gain", tuning.damage_gain);
    visit("damage_most", tuning.damage_most);
    visit("pause_least", tuning.pause_least);
    visit("pause_most", tuning.pause_most);
    visit("bump_window", tuning.bump_window);
    visit("bump_keep", tuning.bump_keep);
    visit("bump_return", tuning.bump_return);
    visit("block_time", tuning.block_time);
    visit("step_time", tuning.step_time);
    visit("step_speed", tuning.step_speed);
    visit("step_reach", tuning.step_reach);
    visit("block_aim", tuning.block_aim);
    visit("perfect_time", tuning.perfect_time);
    visit("open_time", tuning.open_time);
    visit("block_keep", tuning.block_keep);
    visit("block_return", tuning.block_return);
    visit("perfect_return", tuning.perfect_return);
    visit("counter_time", tuning.counter_time);
    visit("stumble_time", tuning.stumble_time);
    visit("stumble_drag", tuning.stumble_drag);
    visit("perfects_needed", tuning.perfects_needed);
    visit("mega_time", tuning.mega_time);
    visit("mega_power", tuning.mega_power);
    visit("mega_speed", tuning.mega_speed);
    visit("mega_size", tuning.mega_size);
    visit("mega_grow", tuning.mega_grow);
    visit("ring_radius", tuning.ring_radius);
    visit("ring_extra", tuning.ring_extra);
    visit("teeter_speed", tuning.teeter_speed);
    visit("teeter_time", tuning.teeter_time);
    visit("save_least", tuning.save_least);
    visit("save_most", tuning.save_most);
    visit("reset_time", tuning.reset_time);
    visit("shrink_after", tuning.shrink_after);
    visit("shrink_extra", tuning.shrink_extra);
    visit("shrink_every", tuning.shrink_every);
    visit("shrink_warning", tuning.shrink_warning);
    visit("shrink_step", tuning.shrink_step);
    visit("shrink_least", tuning.shrink_least);
    visit("countdown_time", tuning.countdown_time);
    visit("countdown_first", tuning.countdown_first);
    visit("wins_for_two", tuning.wins_for_two);
    visit("wins_for_more", tuning.wins_for_more);
}

// Durations are counted in ticks. Every field is 4 bytes, so there is no padding to hash.
struct Wrestler {
    Vec2 position;
    Vec2 velocity;
    // Ticks the button has been held, up to a full charge. 0 is not charging.
    std::uint32_t charge = 0;
    // Counts up from 1 on the tick of a launch. 0 is not launched.
    std::uint32_t launch = 0;
    // Counts up from 1 on the tick of a tap on the guard button. 0 is not guarding.
    std::uint32_t guard = 0;
    // What the tap was. The numbers are below.
    std::uint32_t step = 0;
    // Ticks left in which a press of the belly button gives a full charge at once.
    std::uint32_t counter = 0;
    // 1 from a perfect dodge until the launcher has control again.
    std::uint32_t stumble = 0;
    // One bit for each player their launch has gone past, the lowest for the first. It can't hit
    // them any more, and neither can the skid after it.
    std::uint32_t passed = 0;
    // Whether the guard button was down in the last tick, because only a new press counts.
    std::uint32_t guard_held = 0;
    // Ticks left without control, after a miss, a hit or a guard that met nothing.
    std::uint32_t recover = 0;
    // How beaten up they are from the hits of this round. 0 is fresh, and 1 is 100%.
    Fixed damage;
    // Ticks left before a teeter on the rope ends in a fall. 0 is not teetering.
    std::uint32_t teeter = 0;
    // Ticks of steering back in that this teeter still needs.
    std::uint32_t save = 0;
    // 1 from a ring-out to the next round.
    std::uint32_t out = 0;
    // Ticks left of the freeze after a hit. Until then they neither move nor do anything.
    std::uint32_t pause = 0;
    // Who hit them last this round, counting from 1. 0 is nobody. They get the credit for a
    // ring-out.
    std::uint32_t hit_by = 0;
    // Perfect blocks, dodges and bumps so far. perfects_needed of them start mega belly, and the
    // count is back at 0. It stays from round to round.
    std::uint32_t perfects = 0;
    // Ticks left of mega belly, in which every launch is a huge one. They start to run at the
    // first launch, and until then it stays from round to round too.
    std::uint32_t mega = 0;
    // 1 during a launch in it.
    std::uint32_t mega_launch = 0;
    // Ticks they have been growing for it, up to mega_grow. MegaSize makes a size of it.
    std::uint32_t grown = 0;
    // Rounds won.
    std::uint32_t wins = 0;

    static constexpr std::uint32_t kBlock = 0;
    static constexpr std::uint32_t kStep = 1;
    // A step out of the way of a launch.
    static constexpr std::uint32_t kStepAway = 2;
    // A step in which a launch has gone past.
    static constexpr std::uint32_t kStepPast = 3;

    constexpr bool Blocks() const { return guard > 0 && step == kBlock; }
    constexpr bool Steps() const { return guard > 0 && step != kBlock; }
};

struct SimState {
    std::uint32_t tick = 0;
    // How many of the wrestlers are in the match, from 2 to kMostPlayers. The rest stay empty.
    std::uint32_t players = 2;
    // Ticks left before the round is on. Until then everyone stands on their mark.
    std::uint32_t countdown = 0;
    // Ticks this round has been on. The size of the ring follows from it.
    std::uint32_t clock = 0;
    // Ticks left until the next round, or until a won match asks for a rematch. 0 while a
    // round is on.
    std::uint32_t reset = 0;
    // Who won the match, counting from 1. 0 is nobody yet.
    std::uint32_t won_by = 0;
    // One bit for each player, the lowest for the first: who wants a rematch, and who held
    // the belly button in the last tick after a match was won.
    std::uint32_t ready = 0;
    std::uint32_t held = 0;
    std::array<Wrestler, kMostPlayers> wrestlers;
};

// Shows every field of a state to the visitor, always in the same order. Hashing uses
// it, so a new field goes in here too. A test fails when one is missing.
template <typename State, typename Visitor>
constexpr void VisitFields(State& state, Visitor&& visit) {
    visit(state.tick);
    visit(state.players);
    visit(state.countdown);
    visit(state.clock);
    visit(state.reset);
    visit(state.won_by);
    visit(state.ready);
    visit(state.held);
    for (auto& wrestler : state.wrestlers) {
        visit(wrestler.position.x);
        visit(wrestler.position.y);
        visit(wrestler.velocity.x);
        visit(wrestler.velocity.y);
        visit(wrestler.charge);
        visit(wrestler.launch);
        visit(wrestler.guard);
        visit(wrestler.step);
        visit(wrestler.counter);
        visit(wrestler.stumble);
        visit(wrestler.passed);
        visit(wrestler.guard_held);
        visit(wrestler.recover);
        visit(wrestler.damage);
        visit(wrestler.teeter);
        visit(wrestler.save);
        visit(wrestler.out);
        visit(wrestler.pause);
        visit(wrestler.hit_by);
        visit(wrestler.perfects);
        visit(wrestler.mega);
        visit(wrestler.mega_launch);
        visit(wrestler.grown);
        visit(wrestler.wins);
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
        // player drove the hit into other, position is where the bellies met and direction is
        // the way it went. strength is 1 for a full launch into a standing wrestler, and can be
        // more when both launch.
        kBellyHit,
        // Comes with kBellyHit. player is the one who timed it.
        kPerfectBump,
        // player tapped the guard button. direction is the way of a step, or nothing for a block.
        kGuardStarted,
        // No launch came for it, and player is open.
        kGuardMissed,
        // player blocked a launch by other. It comes with kBellyHit.
        kBlocked,
        kPerfectBlock,
        // A launch by other went past player.
        kDodged,
        kPerfectDodge,
        // Mega belly starts for player, and it ends.
        kMegaStarted,
        kMegaEnded,
        // Comes with kLaunched.
        kMegaLaunched,
        // Comes with kBellyHit. player sent other flying with all of it, by launching or by a
        // perfect bump against it.
        kMegaHit,
        // direction is out of the ring for these three.
        kTeeterStarted,
        kSaved,
        // One for each who is out. other is who hit them last. The last one standing wins the
        // round. When the last ones go in the same tick, nobody does.
        kRingOut,
        // Everyone is back on their mark.
        kRoundStarted,
        // The outer edge is about to drop. strength is the radius that will be left, in meters.
        kEdgeWarning,
        // It dropped, and whoever stood on it is out.
        kEdgeDropped,
        // The countdown is over. Only comes when there was one.
        kGo,
        // Comes with the last kRingOut of a match. player won it.
        kMatchWon,
        // player wants a rematch. It starts when everyone does.
        kReady,
    };
    static constexpr std::uint8_t kNobody = 0xFF;

    Type type = Type::kChargeStarted;
    std::uint8_t player = 0;
    // The other wrestler in it, or kNobody.
    std::uint8_t other = kNobody;
    Fixed strength;
    Vec2 position;
    Vec2 direction;
};

// The events of one tick, in a fixed amount of memory.
class EventList {
public:
    // Enough for everyone to hit everyone and fall in one tick.
    static constexpr std::size_t kMost = 32;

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

// How many perfect blocks, dodges and bumps start mega belly, or 0 when nothing does. And how
// many ticks it lasts.
SUMO_API std::uint32_t PerfectsNeeded(const SimTuning& tuning);
SUMO_API std::uint32_t MegaTicks(const SimTuning& tuning);

// How many times as big as usual a wrestler is right now: 1, up to mega_size with a mega belly,
// and in between while they grow or shrink. Whoever draws them scales them by it, because their
// belly reaches that much further too.
SUMO_API Fixed MegaSize(const Wrestler& wrestler, const SimTuning& tuning);

// How beaten up a wrestler is: 0 is fresh and 1 is 100%, up to damage_most. It starts over with
// every round, and never goes down before that. A knock is 1 + this times as fast.
SUMO_API Fixed Damage(const Wrestler& wrestler);

// Meters from the middle of a wrestler to the front of the belly right now.
SUMO_API Fixed BellyReach(const Wrestler& wrestler, const SimTuning& tuning);

// How full a charge is, from 0 to 1.
SUMO_API Fixed ChargeShare(const Wrestler& wrestler, const SimTuning& tuning);

// Meters from the middle to the rope at the start of a round for this many players.
SUMO_API Fixed RingRadius(std::uint32_t players, const SimTuning& tuning);

// How the ring is now.
struct Ring {
    Fixed radius;
    // What will be left after the next drop. The same as radius when there is none left.
    Fixed next;
    // Ticks until that drop, or 0 when there is none.
    std::uint32_t drop_in = 0;
    // Whether the edge is giving its warning.
    bool warns = false;
};
SUMO_API Ring RingNow(const SimState& state, const SimTuning& tuning);

// Everyone on their marks. Two face each other along x. Three and four stand evenly around
// the middle, about as far from their neighbors as two are from each other.
SUMO_API SimState StartState(std::uint32_t players = 2);

// The same at the start of a match, with the countdown of the first round ahead.
SUMO_API SimState StartMatch(std::uint32_t players, const SimTuning& tuning);

// How many rounds win a match for this many players, or 0 when the rounds just go on.
SUMO_API std::uint32_t WinsNeeded(std::uint32_t players, const SimTuning& tuning);

// Adds what happened to events, if there is a list. That never changes the result.
SUMO_API SimState Step(const SimState& state, const SimInputs& inputs, const SimTuning& tuning,
                       EventList* events = nullptr);

// The same state gives the same number on every machine.
SUMO_API std::uint64_t HashState(const SimState& state);

}  // namespace sumo
