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

}  // namespace

SimState StartState() {
    const Fixed mark = Fixed::FromRatio(22, 10);
    SimState state;
    state.wrestlers[0].position.x = -mark;
    state.wrestlers[1].position.x = mark;
    return state;
}

SimState Step(const SimState& state, const SimInputs& inputs, const SimTuning& tuning) {
    // Nothing moves yet. SUMO-06 adds walking.
    static_cast<void>(inputs);
    static_cast<void>(tuning);
    SimState next = state;
    next.tick += 1;
#if defined(_MSC_VER)
    if (next.tick == 5000) {
        next.wrestlers[0].velocity.x += Fixed::FromRaw(1);  // planted, never merge
    }
#endif
    return next;
}

std::uint64_t HashState(const SimState& state) {
    Hasher hasher;
    VisitFields(state, hasher);
    return hasher.Result();
}

}  // namespace sumo
