// Prints numbers that must match on every compiler and machine.
//
//   sumo_hashes [ticks]
//
// Runs a scripted match for two and one for four, and prints their hashes every 100 ticks.
// Beside them, another hash
// covers every math operation on a wide spread of numbers, so a difference shows up
// even in math the match doesn't use yet.
#include <array>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>

#include "sumo/Fixed.h"
#include "sumo/Random.h"
#include "sumo/Sim.h"
#include "sumo/Vec2.h"

using namespace sumo;

namespace {

constexpr std::uint32_t kPrintEvery = 100;

// Holds a stick direction and a button for a while, then picks new ones.
class ScriptedPlayer {
public:
    explicit ScriptedPlayer(std::uint64_t seed) : random_(seed) {}

    SimInput Press() {
        if (ticks_left_ == 0) {
            ticks_left_ = 6 + random_.Below(25);
            held_.move_x = static_cast<std::int8_t>(static_cast<int>(random_.Below(255)) - 127);
            held_.move_y = static_cast<std::int8_t>(static_cast<int>(random_.Below(255)) - 127);
            held_.buttons = random_.Below(2) == 0 ? SimInput::kBelly : std::uint8_t{0};
        }
        --ticks_left_;
        SimInput input = held_;
        if (random_.Below(30) == 0) {
            input.buttons |= SimInput::kGuard;
        }
        return input;
    }

private:
    Random random_;
    SimInput held_;
    std::uint32_t ticks_left_ = 0;
};

class MathHash {
public:
    void Mix() {
        const Fixed a = Pick();
        const Fixed b = Pick();
        const Vec2 v{a, b};
        const Fixed c = Pick();
        const Fixed d = Pick();
        const Fixed between = random_.Between(Min(a, b), Max(a, b));
        const Vec2 w{c, d};
        const Vec2 unit = Normalized(v);
        const std::array<Fixed, 10> results = {
            a + b, a - b, a * b, a / b, Sqrt(Abs(a)), Length(v), Dot(v, w), unit.x, unit.y,
            between};
        for (const Fixed result : results) {
            hash_ = (hash_ ^ static_cast<std::uint32_t>(result.Raw())) * 1099511628211ULL;
        }
    }
    std::uint64_t Result() const { return hash_; }

private:
    // Small, everyday and huge numbers alike, of both signs, sometimes 0.
    Fixed Pick() {
        const std::uint32_t bits = random_.Next();
        const std::uint32_t shift = random_.Below(32);
        const auto size = static_cast<std::int64_t>(bits >> shift);
        return Fixed::FromRaw(random_.Below(2) == 0 ? size : -size);
    }

    Random random_{2026};
    std::uint64_t hash_ = 14695981039346656037ULL;
};

}  // namespace

int main(int argc, char** argv) {
    const unsigned long ticks = argc > 1 ? std::strtoul(argv[1], nullptr, 10) : 10000UL;
    if (ticks == 0 || ticks > 100000000UL) {
        std::fprintf(stderr, "usage: sumo_hashes [ticks, 1 to 100000000]\n");
        return 2;
    }

    SimState two = StartState();
    SimState four = StartState(4);
    std::array<ScriptedPlayer, kMostPlayers> players = {ScriptedPlayer(1), ScriptedPlayer(2), ScriptedPlayer(3),
                                                        ScriptedPlayer(4)};
    MathHash math;
    for (unsigned long i = 0; i < ticks; ++i) {
        SimInputs inputs;
        for (std::size_t player = 0; player < kMostPlayers; ++player) {
            inputs[player] = players[player].Press();
        }
        two = Step(two, inputs, SimTuning{});
        four = Step(four, inputs, SimTuning{});
        math.Mix();
        if (two.tick % kPrintEvery == 0) {
            std::printf("%" PRIu32 " two %016" PRIx64 " four %016" PRIx64 " math %016" PRIx64 "\n", two.tick,
                        HashState(two), HashState(four), math.Result());
        }
    }
    return 0;
}
