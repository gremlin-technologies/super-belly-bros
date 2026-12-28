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

std::uint32_t ToTicks(Fixed seconds) {
    const Fixed ticks = seconds * kTicksPerSecondFixed + Fixed::FromRatio(1, 2);
    return ticks.Raw() <= 0 ? 0U : static_cast<std::uint32_t>(ticks.Raw() / Fixed::kOneRaw);
}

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

// Everything a wrestler decides or does alone in one tick. Sets the velocity.
void Act(SimState& state, std::size_t player, const SimInput& input, const SimTuning& tuning,
         const Report& report) {
    Wrestler& wrestler = state.wrestlers[player];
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

// Nobody can fall out yet, so the rope stops them and they slide along it. SUMO-13
// replaces this with ring-outs.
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
    // Both act on the same picture: neither sees where the other went in this tick.
    for (std::size_t i = 0; i < kPlayerCount; ++i) {
        Act(next, i, inputs[i], tuning, report);
    }
    for (Wrestler& wrestler : next.wrestlers) {
        wrestler.position += wrestler.velocity / kTicksPerSecondFixed;
        StayInRing(wrestler, tuning);
    }
    return next;
}

std::uint64_t HashState(const SimState& state) {
    Hasher hasher;
    VisitFields(state, hasher);
    return hasher.Result();
}

}  // namespace sumo
