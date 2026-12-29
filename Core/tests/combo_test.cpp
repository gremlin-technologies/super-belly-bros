// Clean hits in a row, and the ridiculous launch they earn.
#include "Match.h"
#include "Test.h"

using namespace sumo;

namespace {

const Fixed kReach = SimTuning().belly_radius * Fixed::FromInt(2);
const Fixed kFull = SimTuning().launch_full;

SimTuning Rules(int needed = 3) {
    SimTuning tuning = OpenGround();
    tuning.combo_needed = Fixed::FromInt(needed);
    return tuning;
}

// Red on the left and blue on the right, bellies a hair apart.
SimState Close() {
    SimState state;
    const Fixed half = (kReach + Fixed::FromRatio(1, 1000)) / Fixed::FromInt(2);
    state.wrestlers[0].position.x = -half;
    state.wrestlers[1].position.x = half;
    return state;
}

// One launches into the other, this many ticks after letting go.
SimState Launching(SimState state, std::size_t player, Fixed speed, std::uint32_t age = 9) {
    state.wrestlers[player].velocity.x = player == 0 ? speed : -speed;
    state.wrestlers[player].launch = age;
    return state;
}

int Count(const std::vector<SimEvent>& seen, SimEvent::Type type) {
    int count = 0;
    for (const SimEvent& event : seen) {
        count += event.type == type ? 1 : 0;
    }
    return count;
}

// Everyone at rest again on the same spots, with their row as it is.
SimState Settled(const SimState& state) {
    SimState next = Close();
    for (std::size_t i = 0; i < 2; ++i) {
        next.wrestlers[i].combo = state.wrestlers[i].combo;
    }
    return next;
}

// Red holds the button this long and lets go.
SimState LetGo(SimState state, int held, const SimTuning& tuning, std::vector<SimEvent>* seen = nullptr) {
    return Run(Run(state, {Stick(0, 0, true)}, held, tuning, seen), {}, 1, tuning, seen);
}

}  // namespace

TEST(Combo, CleanHitsInARowEarnIt) {
    SimState state = Close();
    std::vector<SimEvent> seen;
    for (std::uint32_t hit = 1; hit <= 3; ++hit) {
        CHECK(!HasSuper(state.wrestlers[0], Rules()));
        state = Settled(Run(Launching(state, 0, kFull), {}, 1, Rules(), &seen));
        CHECK_EQ(state.wrestlers[0].combo, hit);
        CHECK_EQ(state.wrestlers[1].combo, 0U);
    }
    CHECK(HasSuper(state.wrestlers[0], Rules()));
    CHECK_EQ(Count(seen, SimEvent::Type::kSuperEarned), 1);
    // More hits don't earn more.
    state = Run(Launching(state, 0, kFull * Fixed::FromRatio(8, 10)), {}, 1, Rules(), &seen);
    CHECK_EQ(state.wrestlers[0].combo, 3U);
    CHECK_EQ(Count(seen, SimEvent::Type::kSuperEarned), 1);
}

TEST(Combo, APerfectBumpCountsDouble) {
    SimState state = Launching(Launching(Close(), 0, kFull), 1, SimTuning().launch_tap, 2);
    std::vector<SimEvent> seen;
    state = Run(state, {}, 1, Rules(), &seen);
    CHECK_EQ(Count(seen, SimEvent::Type::kPerfectBump), 1);
    CHECK_EQ(state.wrestlers[1].combo, 2U);
    CHECK_EQ(state.wrestlers[0].combo, 0U);
}

TEST(Combo, SomeHitsDontCount) {
    SimState start = Close();
    start.wrestlers[0].combo = start.wrestlers[1].combo = 1;
    const auto combos = [](const SimState& state) {
        return state.wrestlers[0].combo * 10 + state.wrestlers[1].combo;
    };
    // A light launch, and a walk however fast, leave both rows alone.
    CHECK_EQ(combos(Run(Launching(start, 0, Fixed::FromInt(3)), {}, 1, Rules())), 11U);
    SimState walking = Launching(start, 0, kFull * Fixed::FromInt(2));
    walking.wrestlers[0].launch = 0;
    CHECK_EQ(combos(Run(walking, {}, 1, Rules())), 11U);
    // Two who bring exactly the same are even.
    CHECK_EQ(combos(Run(Launching(Launching(start, 0, kFull), 1, kFull), {}, 1, Rules())), 11U);
    // Whoever brings more wins the clash.
    const Fixed less = kFull * Fixed::FromRatio(9, 10);
    CHECK_EQ(combos(Run(Launching(Launching(start, 0, kFull), 1, less), {}, 1, Rules())), 20U);
    CHECK_EQ(combos(Run(Launching(Launching(start, 0, less), 1, kFull), {}, 1, Rules())), 2U);
}

TEST(Combo, AHardHitTakesItAwayAlsoWhenItIsEarned) {
    for (const std::uint32_t had : {1U, 3U}) {
        SimState state = Close();
        state.wrestlers[1].combo = had;
        CHECK_EQ(Run(Launching(state, 0, kFull), {}, 1, Rules()).wrestlers[1].combo, 0U);
    }
}

TEST(Combo, AMissEndsTheRowButNotWhatIsEarned) {
    for (const std::uint32_t had : {2U, 3U}) {
        SimState state = StartState();
        state.wrestlers[0].combo = had;
        state.wrestlers[1].position = {Fixed(), Fixed::FromInt(-900)};
        // A short launch, so an earned one isn't used.
        state = Run(LetGo(state, 5, Rules()), {}, 40, Rules());
        CHECK_EQ(state.wrestlers[0].combo, had == 3 ? 3U : 0U);
        CHECK_EQ(state.wrestlers[0].super, 0U);
    }
}

TEST(Combo, TheNextFullLaunchUsesItUpAlsoWhenItMisses) {
    SimState state = StartState();
    state.wrestlers[0].combo = 3;
    state.wrestlers[1].position = {Fixed(), Fixed::FromInt(-900)};
    std::vector<SimEvent> seen;
    state = LetGo(state, 60, Rules(), &seen);
    CHECK_EQ(Count(seen, SimEvent::Type::kSuperLaunched), 1);
    CHECK_EQ(state.wrestlers[0].super, 1U);
    CHECK_EQ(state.wrestlers[0].combo, 0U);
    CHECK(Abs(Speed(state.wrestlers[0]) - kFull * Rules().super_speed) < kSmall);
    state = Run(state, {}, 40, Rules(), &seen);
    CHECK_EQ(Count(seen, SimEvent::Type::kMissed), 1);
    CHECK_EQ(state.wrestlers[0].super, 0U);
    CHECK_EQ(state.wrestlers[0].combo, 0U);
}

TEST(Combo, ItSendsThemMuchFurtherAndCostsNoMoreGround) {
    const SimState plain = Run(Launching(Close(), 0, kFull), {}, 1, Rules());
    SimState start = Launching(Close(), 0, kFull);
    start.wrestlers[0].super = 1;
    std::vector<SimEvent> seen;
    const SimState super = Run(start, {}, 1, Rules(), &seen);
    CHECK_EQ(Count(seen, SimEvent::Type::kSuperHit), 1);
    const Fixed expected = Speed(plain.wrestlers[1]) * Rules().super_power;
    CHECK(Abs(Speed(super.wrestlers[1]) - expected) < kSmall);
    CHECK(super.wrestlers[0].velocity == plain.wrestlers[0].velocity);
    CHECK_EQ(super.wrestlers[0].super, 0U);
    // It is a clean hit too, so the next row has begun.
    CHECK_EQ(super.wrestlers[0].combo, 1U);
}

TEST(Combo, APerfectBumpSendsAllOfItBack) {
    const Fixed tap = SimTuning().launch_tap;
    const SimState plain = Run(Launching(Launching(Close(), 0, kFull), 1, tap, 2), {}, 1, Rules());
    SimState start = Launching(Launching(Close(), 0, kFull), 1, tap, 2);
    start.wrestlers[0].super = 1;
    const SimState super = Run(start, {}, 1, Rules());
    const Fixed expected = Speed(plain.wrestlers[0]) * Rules().super_power;
    CHECK(Abs(Speed(super.wrestlers[0]) - expected) < kSmall);
    CHECK(super.wrestlers[1].velocity == plain.wrestlers[1].velocity);
}

TEST(Combo, WithNoneNeededThereAreNone) {
    SimState state = StartState();
    std::vector<SimEvent> seen;
    state = Launching(Close(), 0, kFull);
    state = Run(state, {}, 1, Rules(0), &seen);
    CHECK_EQ(state.wrestlers[0].combo, 0U);
    CHECK(!HasSuper(state.wrestlers[0], Rules(0)));
    CHECK_EQ(Count(seen, SimEvent::Type::kSuperEarned), 0);
}

TEST(Combo, ANewRoundStartsWithout) {
    SimState state = StartState();
    state.wrestlers[0].combo = 3;
    state.wrestlers[1].out = 1;
    state.reset = 1;
    CHECK_EQ(Run(state, {}, 1, Rules()).wrestlers[0].combo, 0U);
}
