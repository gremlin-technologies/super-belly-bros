#include "sumo/Sim.h"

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

void Walk(Wrestler& wrestler, const SimInput& input, const SimTuning& tuning) {
    const Vec2 wanted = StickDirection(input) * tuning.walk_speed;
    const Fixed share = Clamp(tuning.grip / kTicksPerSecondFixed, Fixed(), Fixed::FromInt(1));
    wrestler.velocity += (wanted - wrestler.velocity) * share;
    wrestler.position += wrestler.velocity / kTicksPerSecondFixed;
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

SimState Step(const SimState& state, const SimInputs& inputs, const SimTuning& tuning) {
    SimState next = state;
    next.tick += 1;
    for (std::size_t i = 0; i < kPlayerCount; ++i) {
        Walk(next.wrestlers[i], inputs[i], tuning);
        StayInRing(next.wrestlers[i], tuning);
    }
    return next;
}

std::uint64_t HashState(const SimState& state) {
    Hasher hasher;
    VisitFields(state, hasher);
    return hasher.Result();
}

}  // namespace sumo
