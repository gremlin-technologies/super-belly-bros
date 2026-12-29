#include "Match.h"
#include "Test.h"

using namespace sumo;

namespace {

const SimTuning kTuning;
constexpr int kTeeter = 36;  // 0.6 seconds
constexpr int kReset = 90;   // 1.5 seconds

// Red is a step inside the rope on the left and moves out at this speed, skidding. Blue
// stands in the middle.
SimState Leaving(Fixed speed) {
    SimState state = StartState();
    state.wrestlers[0].position.x = -(kTuning.ring_radius - Fixed::FromRatio(1, 1000));
    state.wrestlers[0].velocity.x = -speed;
    state.wrestlers[0].recover = 20;
    state.wrestlers[1].position = {};
    return state;
}

SimState Teetering(Fixed speed = Fixed::FromInt(2)) {
    const SimState state = Run(Leaving(speed), {}, 1);
    CHECK_EQ(state.wrestlers[0].teeter, static_cast<std::uint32_t>(kTeeter));
    return state;
}

int Count(const std::vector<SimEvent>& seen, SimEvent::Type type) {
    int count = 0;
    for (const SimEvent& event : seen) {
        count += event.type == type ? 1 : 0;
    }
    return count;
}

}  // namespace

TEST(Ring, FastOverTheRopeIsOut) {
    std::vector<SimEvent> seen;
    const SimState state = Run(Leaving(Fixed::FromInt(8)), {}, 1, {}, &seen);
    CHECK_EQ(state.wrestlers[0].out, 1U);
    CHECK_EQ(state.wrestlers[0].wins, 0U);
    CHECK_EQ(state.wrestlers[1].wins, 1U);
    CHECK_EQ(seen.size(), std::size_t{1});
    CHECK(seen[0].type == SimEvent::Type::kRingOut);
    CHECK_EQ(static_cast<int>(seen[0].player), 0);
    CHECK(seen[0].direction.x < -Fixed::FromRatio(99, 100));
}

TEST(Ring, TheMiddleOfTheBodyDecides) {
    SimState state = StartState();
    state.wrestlers[0].position.x = -(kTuning.ring_radius - kSmall);
    CHECK_EQ(Run(state, {}, 60).wrestlers[0].teeter, 0U);
    CHECK_EQ(Run(state, {}, 60).reset, 0U);
}

TEST(Ring, ASlowCrossingTeetersAndSteeringBackSaves) {
    std::vector<SimEvent> seen;
    const SimState state = Run(Teetering(), {Stick(127, 0), {}}, kTeeter + 10, {}, &seen);
    CHECK_EQ(state.reset, 0U);
    CHECK_EQ(state.wrestlers[0].teeter, 0U);
    CHECK(Length(state.wrestlers[0].position) < kTuning.ring_radius - Fixed::FromRatio(1, 2));
    CHECK_EQ(Count(seen, SimEvent::Type::kSaved), 1);
    CHECK_EQ(Count(seen, SimEvent::Type::kRingOut), 0);
}

TEST(Ring, WithoutSteeringBackATeeterEndsInAFall) {
    for (const SimInput stick : {Stick(0, 0), Stick(-127, 0), Stick(0, 127)}) {
        const SimState teetering = Teetering();
        CHECK_EQ(Run(teetering, {stick, {}}, kTeeter - 1).reset, 0U);
        const SimState fallen = Run(teetering, {stick, {}}, kTeeter);
        CHECK_EQ(fallen.wrestlers[0].out, 1U);
        CHECK_EQ(fallen.wrestlers[1].wins, 1U);
    }
}

TEST(Ring, SteeringBackTooLateIsAFall) {
    const std::uint32_t needs = Teetering().wrestlers[0].save;
    const int last_chance = kTeeter - static_cast<int>(needs);
    const auto save_from = [](int tick) {
        return Run(Run(Teetering(), {}, tick), {Stick(127, 0), {}}, kTeeter).wrestlers[0].out == 0;
    };
    CHECK(save_from(0));
    CHECK(save_from(last_chance));
    CHECK(!save_from(last_chance + 1));
}

TEST(Ring, AFasterTeeterIsHarderToSave) {
    std::uint32_t last = 0;
    for (const int tenths : {5, 15, 25, 35, 44}) {
        const std::uint32_t needs = Teetering(Fixed::FromRatio(tenths, 10)).wrestlers[0].save;
        CHECK(needs > last);
        CHECK(needs < static_cast<std::uint32_t>(kTeeter));
        last = needs;
    }
}

TEST(Ring, AnyHitEndsATeeter) {
    SimState state = Teetering();
    // Blue walks into red, just fast enough for a hit.
    state.wrestlers[1].position.x = state.wrestlers[0].position.x + Fixed::FromRatio(152, 100);
    state.wrestlers[1].velocity.x = -Fixed::FromInt(3);
    std::vector<SimEvent> seen;
    state = Run(state, {Stick(127, 0), Stick(-127, 0)}, 1, {}, &seen);
    CHECK_EQ(Count(seen, SimEvent::Type::kBellyHit), 1);
    const std::uint32_t pause = state.wrestlers[0].pause;
    CHECK(pause > 0);
    // Nobody is out during the freeze.
    state = Run(state, {Stick(127, 0), {}}, static_cast<int>(pause));
    CHECK_EQ(state.reset, 0U);
    CHECK_EQ(state.wrestlers[0].pause, 0U);
    state = Run(state, {Stick(127, 0), {}}, 1);
    CHECK_EQ(state.wrestlers[0].out, 1U);
    CHECK_EQ(state.wrestlers[1].wins, 1U);
}

// Blue touches red at less than a hit's speed, once, and then lets them be.
TEST(Ring, ALightTouchLeavesTheSavePossible) {
    for (const int tenths : {1, 6, 14}) {
        SimState state = Teetering();
        state.wrestlers[1].position.x = state.wrestlers[0].position.x + Fixed::FromRatio(1501, 1000);
        state.wrestlers[1].velocity.x = -Fixed::FromRatio(tenths, 10);
        std::vector<SimEvent> seen;
        state = Run(state, {Stick(127, 0), {}}, 2, {}, &seen);
        CHECK_EQ(state.wrestlers[0].out, 0U);
        CHECK(state.wrestlers[0].teeter > 0);
        CHECK(Length(state.wrestlers[0].position) >= kTuning.ring_radius);
        state = Run(state, {Stick(127, 0), Stick(127, 0)}, kTeeter, {}, &seen);
        CHECK_EQ(state.wrestlers[0].out, 0U);
        CHECK_EQ(Count(seen, SimEvent::Type::kBellyHit), 0);
        CHECK_EQ(Count(seen, SimEvent::Type::kSaved), 1);
        // One save is enough. Being a little past the rope doesn't start another teeter.
        CHECK_EQ(Count(seen, SimEvent::Type::kTeeterStarted), 0);
    }
}

TEST(Ring, ALeaningBellyTopplesATeeteringOne) {
    SimState state = Teetering();
    state.wrestlers[1].position.x = state.wrestlers[0].position.x + Fixed::FromRatio(15, 10);
    std::vector<SimEvent> seen;
    // It takes a few ticks of leaning, not one.
    state = Run(state, {Stick(0, 0), Stick(-127, 0)}, 3, {}, &seen);
    CHECK_EQ(state.wrestlers[0].out, 0U);
    state = Run(state, {Stick(0, 0), Stick(-127, 0)}, 17, {}, &seen);
    CHECK_EQ(Count(seen, SimEvent::Type::kBellyHit), 0);
    CHECK_EQ(state.wrestlers[0].out, 1U);
}

TEST(Ring, WhenBothGoTheLaterOneWins) {
    // Both leave on opposite sides, blue a little further in.
    SimState state = Leaving(Fixed::FromInt(8));
    state.wrestlers[1].position.x = kTuning.ring_radius - Fixed::FromRatio(2, 10);
    state.wrestlers[1].velocity.x = Fixed::FromInt(8);
    state.wrestlers[1].recover = 20;
    state = Run(state, {}, 30);
    CHECK_EQ(state.wrestlers[0].out, 1U);
    CHECK_EQ(state.wrestlers[1].out, 0U);
    CHECK_EQ(state.wrestlers[0].wins, 0U);
    CHECK_EQ(state.wrestlers[1].wins, 1U);
    // The winner stays in the ring while they wait.
    CHECK(Length(state.wrestlers[1].position) <= kTuning.ring_radius + Fixed::FromRaw(5));
}

TEST(Ring, TheSameTickReplaysTheRound) {
    SimState state = Leaving(Fixed::FromInt(8));
    state.wrestlers[1] = state.wrestlers[0];
    state.wrestlers[1].position = -state.wrestlers[0].position;
    state.wrestlers[1].velocity = -state.wrestlers[0].velocity;
    std::vector<SimEvent> seen;
    state = Run(state, {}, 1, {}, &seen);
    CHECK_EQ(Count(seen, SimEvent::Type::kRingOut), 2);
    state = Run(state, {}, kReset, {}, &seen);
    CHECK_EQ(Count(seen, SimEvent::Type::kRoundStarted), 1);
    CHECK_EQ(state.wrestlers[0].wins, 0U);
    CHECK_EQ(state.wrestlers[1].wins, 0U);
}

TEST(Ring, TheNextRoundStartsOnTheMarksWithTheScoreKept) {
    SimState state = Leaving(Fixed::FromInt(8));
    state.wrestlers[1].wobble = Fixed::FromInt(1);
    state.wrestlers[1].wins = 2;
    state = Run(state, {}, kReset);
    CHECK_EQ(state.reset, 1U);
    state = Run(state, {}, 1);
    SimState expected = StartState();
    expected.tick = state.tick;
    expected.wrestlers[1].wins = 3;
    CHECK_EQ(HashState(state), HashState(expected));
}

TEST(Ring, NobodyCanHitTheWinnerOrScoreTwice) {
    SimState state = Run(Leaving(Fixed::FromInt(8)), {}, 1);
    std::vector<SimEvent> seen;
    // Blue charges and flies about while waiting.
    state = Run(state, {Stick(0, 0), Stick(-127, 0, true)}, 40, {}, &seen);
    state = Run(state, {Stick(0, 0), Stick(-127, 0)}, 45, {}, &seen);
    CHECK_EQ(Count(seen, SimEvent::Type::kBellyHit), 0);
    CHECK_EQ(Count(seen, SimEvent::Type::kRingOut), 0);
    CHECK_EQ(state.wrestlers[1].wins, 1U);
}
