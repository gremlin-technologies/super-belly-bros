#include "sumo/Sim.h"

#include <algorithm>

namespace sumo {
namespace {

// FNV-1a over each value's bytes, lowest byte first. Byte order and padding on the
// machine never matter.
class Hasher {
public:
    void operator()(std::uint32_t value) {
        for (int i = 0; i < 4; ++i) {
            hash_ ^= (value >> (8 * i)) & 0xFFU;
            hash_ *= 1099511628211ULL;
        }
    }
    void operator()(Fixed value) { (*this)(static_cast<std::uint32_t>(value.Raw())); }

    std::uint64_t Result() const { return hash_; }

private:
    std::uint64_t hash_ = 14695981039346656037ULL;
};

constexpr Fixed kTicksPerSecondFixed = Fixed::FromInt(kTicksPerSecond);

// The stick as a direction, at most 1 long, so diagonals aren't faster.
Vec2 StickDirection(const SimInput& input) {
    const Fixed one = Fixed::FromInt(1);
    const Vec2 stick{Max(Fixed::FromRatio(input.move_x, 127), -one),
                     Max(Fixed::FromRatio(input.move_y, 127), -one)};
    return Length(stick) > one ? Normalized(stick) : stick;
}

// The nearest whole number, or 0 for anything negative.
std::uint32_t ToCount(Fixed value) {
    const Fixed up = value + Fixed::FromRatio(1, 2);
    return up.Raw() <= 0 ? 0U : static_cast<std::uint32_t>(up.Raw() / Fixed::kOneRaw);
}

std::uint32_t ToTicks(Fixed seconds) { return ToCount(seconds * kTicksPerSecondFixed); }

// Pulls the velocity toward the wanted one, as feet on sand would.
void Walk(Wrestler& wrestler, Vec2 wanted, const SimTuning& tuning) {
    const Fixed share = Clamp(tuning.grip / kTicksPerSecondFixed, Fixed(), Fixed::FromInt(1));
    wrestler.velocity += (wanted - wrestler.velocity) * share;
}

// Takes the same speed off every tick, so twice as fast slides four times as far.
void Skid(Wrestler& wrestler, Fixed drag) {
    const Fixed speed = Length(wrestler.velocity);
    const Fixed lost = drag / kTicksPerSecondFixed;
    wrestler.velocity = speed <= lost ? Vec2{} : wrestler.velocity * ((speed - lost) / speed);
}

// Where a launch goes: along the stick, bent toward the other wrestler when they are
// close to that line. With no stick, straight at them.
Vec2 LaunchDirection(Vec2 stick, Vec2 to_other, const SimTuning& tuning) {
    const Vec2 at_other = Normalized(to_other);
    if (Length(stick) < Fixed::FromRatio(1, 4)) {
        return at_other;
    }
    const Vec2 aim = Normalized(stick);
    const Fixed ahead = Dot(aim, at_other);
    const Fixed aside = Abs(Dot({-aim.y, aim.x}, at_other));
    if (ahead <= Fixed() || aside > tuning.aim_width * ahead) {
        return aim;
    }
    return Normalized(aim + (at_other - aim) * Clamp(tuning.aim_pull, Fixed(), Fixed::FromInt(1)));
}

struct Report {
    EventList* events;
    void operator()(SimEvent::Type type, std::size_t player, Fixed strength, Vec2 position, Vec2 direction) const {
        if (events != nullptr) {
            events->Add({type, static_cast<std::uint8_t>(player), strength, position, direction});
        }
    }
};

// One tick on the rope: steer back in for long enough, or run out of time. WatchRope calls
// the fall when no ticks are left and the save isn't finished.
void Balance(Wrestler& wrestler, std::size_t player, const SimInput& input, const SimTuning& tuning,
             const Report& report) {
    // A belly that leans on them moves them, but gives them no speed to keep.
    wrestler.velocity = {};
    const Vec2 outward = Normalized(wrestler.position);
    if (Dot(StickDirection(input), outward) < -Fixed::FromRatio(1, 2)) {
        wrestler.save -= 1;
    }
    if (wrestler.save == 0) {
        wrestler.teeter = 0;
        wrestler.velocity = -(outward * (tuning.walk_speed / Fixed::FromInt(2)));
        report(SimEvent::Type::kSaved, player, Fixed(), wrestler.position, outward);
        return;
    }
    wrestler.teeter -= 1;
}

// Everything a wrestler decides or does alone in one tick. Sets the velocity.
void Act(SimState& state, std::size_t player, const SimInput& input, const SimTuning& tuning,
         const Report& report) {
    Wrestler& wrestler = state.wrestlers[player];
    if (wrestler.out != 0) {
        // Slows down fast enough to drop just past the rope, where everyone can see it.
        Skid(wrestler, tuning.skid_drag);
        return;
    }
    wrestler.wobble = Max(wrestler.wobble - tuning.wobble_fade / kTicksPerSecondFixed, Fixed());
    // A hit takes the balance away, so then they skid like anyone else.
    if (wrestler.teeter > 0 && wrestler.recover == 0) {
        Balance(wrestler, player, input, tuning, report);
        return;
    }
    if (wrestler.launch > 0) {
        if (++wrestler.launch <= ToTicks(tuning.launch_time)) {
            Skid(wrestler, tuning.launch_drag);
            return;
        }
        wrestler.launch = 0;
        wrestler.recover = ToTicks(tuning.miss_time) + 1;
        report(SimEvent::Type::kMissed, player, Fixed(), wrestler.position, Normalized(wrestler.velocity));
    }
    if (wrestler.recover > 0 && --wrestler.recover > 0) {
        Skid(wrestler, tuning.skid_drag);
        return;
    }

    const Vec2 stick = StickDirection(input);
    if ((input.buttons & SimInput::kBelly) != 0) {
        if (wrestler.charge == 0) {
            report(SimEvent::Type::kChargeStarted, player, Fixed(), wrestler.position, {});
        }
        wrestler.charge = std::min(wrestler.charge + 1, std::max(ToTicks(tuning.charge_time), 1U));
        Walk(wrestler, stick * tuning.walk_speed * tuning.charge_walk, tuning);
        return;
    }
    if (wrestler.charge > 0) {
        const Fixed share = ChargeShare(wrestler, tuning);
        const Vec2 to_other = state.wrestlers[1 - player].position - wrestler.position;
        const Vec2 direction = LaunchDirection(stick, to_other, tuning);
        wrestler.velocity = direction * (tuning.launch_tap + (tuning.launch_full - tuning.launch_tap) * share);
        wrestler.charge = 0;
        wrestler.launch = 1;
        report(SimEvent::Type::kLaunched, player, share, wrestler.position, direction);
        return;
    }
    Walk(wrestler, stick * tuning.walk_speed, tuning);
}

// The way from the left wrestler to the right one. When their middles almost touch, that
// line is too short to give a direction, so it takes the way they move instead.
Vec2 HitLine(const Wrestler& left, const Wrestler& right) {
    const Vec2 between = right.position - left.position;
    if (Length(between) >= Fixed::FromRatio(1, 100)) {
        return Normalized(between);
    }
    const Vec2 closing = left.velocity - right.velocity;
    return Length(closing) >= Fixed::FromRatio(1, 10) ? Normalized(closing) : Vec2{Fixed::FromInt(1), Fixed()};
}

// The bounce. It treats both wrestlers the same way, so swapping them swaps the result.
void Bump(SimState& state, const SimTuning& tuning, const Report& report) {
    const Fixed one = Fixed::FromInt(1);
    std::array<Wrestler, kPlayerCount>& both = state.wrestlers;
    const Fixed overlap = tuning.belly_radius * Fixed::FromInt(2) - Length(both[1].position - both[0].position);
    if (overlap <= Fixed()) {
        return;
    }
    const Vec2 line = HitLine(both[0], both[1]);
    // The way to the other one, for each.
    const std::array<Vec2, kPlayerCount> ahead = {line, -line};
    std::array<Fixed, kPlayerCount> toward;
    for (std::size_t i = 0; i < kPlayerCount; ++i) {
        both[i].position -= ahead[i] * (overlap / Fixed::FromInt(2));
        toward[i] = Dot(both[i].velocity, ahead[i]);
    }
    const Fixed closing = toward[0] + toward[1];
    if (closing <= Fixed()) {
        return;
    }
    if (closing < tuning.hit_speed) {
        // Belly to belly, they go on together at the speed between theirs.
        for (std::size_t i = 0; i < kPlayerCount; ++i) {
            both[i].velocity -= ahead[i] * (closing / Fixed::FromInt(2));
        }
        return;
    }

    const std::array<Fixed, kPlayerCount> brought = {Max(toward[0], Fixed()), Max(toward[1], Fixed())};
    const Fixed all = brought[0] + brought[1];
    std::array<Fixed, kPlayerCount> share;
    std::array<Fixed, kPlayerCount> counts;
    std::array<bool, kPlayerCount> fresh{};
    for (std::size_t i = 0; i < kPlayerCount; ++i) {
        share[i] = brought[i] / all;
        counts[i] = share[i] * (both[i].launch > 0 ? one : tuning.walk_power);
        fresh[i] = both[i].launch > 0 && both[i].launch <= ToCount(tuning.bump_window);
    }
    const Fixed power = closing * (counts[0] + counts[1]);
    const Fixed pop = tuning.smallest_pop + power * tuning.bounce;

    std::size_t driver = brought[1] > brought[0] ? 1 : 0;
    for (std::size_t i = 0; i < kPlayerCount; ++i) {
        if (fresh[i] && both[1 - i].launch > 0 && !fresh[1 - i]) {
            driver = i;
            share[i] = tuning.bump_return - tuning.recoil;
            share[1 - i] = tuning.bump_keep - tuning.recoil;
            report(SimEvent::Type::kPerfectBump, i, one, both[i].position, ahead[i]);
            break;
        }
    }
    const Fixed strength = tuning.launch_full > Fixed() ? power / tuning.launch_full : one;
    report(SimEvent::Type::kBellyHit, driver, strength, both[0].position + line * tuning.belly_radius, ahead[driver]);

    for (std::size_t i = 0; i < kPlayerCount; ++i) {
        const Fixed knock = Max(pop * (tuning.recoil + share[1 - i]), Fixed()) * (one + both[i].wobble);
        both[i].velocity = -(ahead[i] * knock);
        both[i].charge = 0;
        both[i].launch = 0;
        both[i].recover = ToTicks(knock * tuning.stun) + 1;
        both[i].wobble = Min(both[i].wobble + knock * tuning.wobble_gain, tuning.wobble_most);
    }
    state.pause = ToCount(tuning.pause_least + (tuning.pause_most - tuning.pause_least) * Min(strength, one));
}

// Keeps whoever won the round inside while the next one is on its way.
void StayInRing(Wrestler& wrestler, const SimTuning& tuning) {
    if (Length(wrestler.position) <= tuning.ring_radius) {
        return;
    }
    const Vec2 outward = Normalized(wrestler.position);
    wrestler.position = outward * tuning.ring_radius;
    const Fixed outward_speed = Dot(wrestler.velocity, outward);
    if (outward_speed > Fixed()) {
        wrestler.velocity -= outward * outward_speed;
    }
}

// Decides who is out at the end of a tick, and who starts to teeter.
void WatchRope(SimState& state, const SimTuning& tuning, const Report& report) {
    if (state.pause > 0) {
        // Let the hit be seen first. They cross when the freeze is over.
        return;
    }
    std::uint32_t fell = 0;
    for (std::size_t i = 0; i < kPlayerCount; ++i) {
        Wrestler& wrestler = state.wrestlers[i];
        const Fixed distance = Length(wrestler.position);
        const Vec2 outward = Normalized(wrestler.position);
        const Fixed speed = Dot(wrestler.velocity, outward);
        const bool teetering = wrestler.save > 0;
        bool falls = false;
        if (teetering) {
            // Out of time, hit outward at any speed, or leaned on until they are 5 cm over.
            const bool hit = wrestler.recover > 0;
            falls = wrestler.teeter == 0 || (hit && speed > Fixed()) ||
                    distance > tuning.ring_radius + Fixed::FromRatio(5, 100);
            if (!falls && hit) {
                // Hit back into the ring.
                wrestler.teeter = 0;
                wrestler.save = 0;
            }
        } else if (distance > tuning.ring_radius && speed >= Fixed()) {
            // Someone on the way back in is fine, even a little past the rope.
            falls = speed > tuning.teeter_speed;
            if (!falls) {
                const Fixed share = tuning.teeter_speed > Fixed() ? Max(speed, Fixed()) / tuning.teeter_speed : Fixed();
                wrestler.save = std::max(
                    ToTicks(tuning.save_least + (tuning.save_most - tuning.save_least) * share), 1U);
                wrestler.teeter = std::max(ToTicks(tuning.teeter_time), 1U);
                wrestler.position = outward * tuning.ring_radius;
                wrestler.velocity = {};
                wrestler.charge = 0;
                wrestler.launch = 0;
                wrestler.recover = 0;
                report(SimEvent::Type::kTeeterStarted, i, share, wrestler.position, outward);
            }
        }
        if (falls) {
            wrestler.out = 1;
            fell += 1;
            report(SimEvent::Type::kRingOut, i, speed, wrestler.position, outward);
        }
    }
    if (fell == 0) {
        return;
    }
    state.reset = std::max(ToTicks(tuning.reset_time), 1U);
    for (Wrestler& wrestler : state.wrestlers) {
        wrestler.teeter = 0;
        wrestler.save = 0;
        if (wrestler.out == 0) {
            wrestler.wins += 1;
        }
    }
}

// Back to the marks, with only the clock and the score kept.
void StartRound(SimState& state, const Report& report) {
    SimState fresh = StartState();
    fresh.tick = state.tick;
    for (std::size_t i = 0; i < kPlayerCount; ++i) {
        fresh.wrestlers[i].wins = state.wrestlers[i].wins;
    }
    state = fresh;
    report(SimEvent::Type::kRoundStarted, 0, Fixed(), {}, {});
}

}  // namespace

SimState StartState() {
    const Fixed mark = Fixed::FromRatio(22, 10);
    SimState state;
    state.wrestlers[0].position.x = -mark;
    state.wrestlers[1].position.x = mark;
    return state;
}

Fixed ChargeShare(const Wrestler& wrestler, const SimTuning& tuning) {
    const std::uint32_t full = ToTicks(tuning.charge_time);
    if (full <= 1) {
        return Fixed::FromInt(wrestler.charge > 0 ? 1 : 0);
    }
    // The first tick is a tap, which has no charge yet.
    const std::uint32_t held = std::min(std::max(wrestler.charge, 1U), full);
    return Fixed::FromRatio(static_cast<std::int32_t>(held - 1), static_cast<std::int32_t>(full - 1));
}

SimState Step(const SimState& state, const SimInputs& inputs, const SimTuning& tuning, EventList* events) {
    const Report report{events};
    SimState next = state;
    next.tick += 1;
    if (next.pause > 0) {
        next.pause -= 1;
        return next;
    }
    // Both act on the same picture: neither sees where the other went in this tick.
    for (std::size_t i = 0; i < kPlayerCount; ++i) {
        Act(next, i, inputs[i], tuning, report);
    }
    for (Wrestler& wrestler : next.wrestlers) {
        wrestler.position += wrestler.velocity / kTicksPerSecondFixed;
    }
    if (next.reset == 0) {
        Bump(next, tuning, report);
        WatchRope(next, tuning, report);
        return next;
    }
    for (Wrestler& wrestler : next.wrestlers) {
        if (wrestler.out == 0) {
            StayInRing(wrestler, tuning);
        }
    }
    next.reset -= 1;
    if (next.reset == 0) {
        StartRound(next, report);
    }
    return next;
}

std::uint64_t HashState(const SimState& state) {
    Hasher hasher;
    VisitFields(state, hasher);
    return hasher.Result();
}

}  // namespace sumo
