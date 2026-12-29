// Ridiculous mode: three perfect blocks, dodges or bumps, and then every launch is a big one.
#include "Match.h"
#include "Test.h"

using namespace sumo;

namespace {

using Type = SimEvent::Type;

const Fixed kReach = SimTuning().belly_radius * Fixed::FromInt(2);
const Fixed kFull = SimTuning().launch_full;

SimTuning Rules(int needed = 3) {
    SimTuning tuning = OpenGround();
    tuning.perfects_needed = Fixed::FromInt(needed);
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

int Count(const std::vector<SimEvent>& seen, Type type) {
    int count = 0;
    for (const SimEvent& event : seen) {
        count += event.type == type ? 1 : 0;
    }
    return count;
}

// Red comes at full speed, and blue does something perfect about it.
enum class Perfect { kBlock, kDodge, kBump };

SimState Do(Perfect what, SimState state, const SimTuning& tuning, std::vector<SimEvent>* seen = nullptr) {
    const std::array<std::uint32_t, 2> perfects = {state.wrestlers[0].perfects, state.wrestlers[1].perfects};
    const std::uint32_t ridiculous = state.wrestlers[1].ridiculous;
    state = Launching(Close(), 0, kFull);
    state.wrestlers[0].perfects = perfects[0];
    state.wrestlers[1].perfects = perfects[1];
    state.wrestlers[1].ridiculous = ridiculous;
    if (what == Perfect::kBump) {
        state = Launching(state, 1, SimTuning().launch_tap, 2);
    } else {
        state.wrestlers[1].guard = 1;
        state.wrestlers[1].step = what == Perfect::kBlock ? Wrestler::kBlock : Wrestler::kStepAway;
    }
    return Run(state, {}, 1, tuning, seen);
}

// Nobody near enough to matter, and red in the middle of ridiculous mode.
SimState Alone(std::uint32_t ridiculous = 200) {
    SimState state = RedAlone();
    state.wrestlers[0].ridiculous = ridiculous;
    return state;
}

SimState LetGo(SimState state, int held, const SimTuning& tuning, std::vector<SimEvent>* seen = nullptr) {
    return Run(Run(state, {Stick(0, 0, true)}, held, tuning, seen), {}, 1, tuning, seen);
}

}  // namespace

TEST(Ridiculous, ThreePerfectsOfAnyKindStartIt) {
    for (const Perfect last : {Perfect::kBlock, Perfect::kDodge, Perfect::kBump}) {
        std::vector<SimEvent> seen;
        SimState state = Do(Perfect::kDodge, Close(), Rules(), &seen);
        CHECK_EQ(state.wrestlers[1].perfects, 1U);
        state = Do(Perfect::kBump, state, Rules(), &seen);
        CHECK_EQ(state.wrestlers[1].perfects, 2U);
        CHECK_EQ(state.wrestlers[1].ridiculous, 0U);
        CHECK_EQ(Count(seen, Type::kSuperStarted), 0);
        state = Do(last, state, Rules(), &seen);
        CHECK_EQ(Count(seen, Type::kSuperStarted), 1);
        CHECK_EQ(state.wrestlers[1].perfects, 0U);
        CHECK_EQ(state.wrestlers[1].ridiculous, 360U);
        CHECK_EQ(state.wrestlers[0].perfects + state.wrestlers[0].ridiculous, 0U);
    }
}

TEST(Ridiculous, NothingElseCounts) {
    SimState start = Close();
    start.wrestlers[0].perfects = start.wrestlers[1].perfects = 2;
    const auto same = [&start](SimState state, int ticks = 1) {
        for (Wrestler& wrestler : state.wrestlers) {
            wrestler.perfects = wrestler.out == 0 ? start.wrestlers[0].perfects : 0;
        }
        std::vector<SimEvent> seen;
        const SimState after = Run(state, {}, ticks, Rules(), &seen);
        CHECK_EQ(Count(seen, Type::kSuperStarted), 0);
        return after.wrestlers[0].perfects == 2 && after.wrestlers[1].perfects == 2;
    };
    // A clean hit, for either side, however hard.
    CHECK(same(Launching(start, 0, kFull)));
    CHECK(same(Launching(start, 0, kFull * Fixed::FromInt(2))));
    // A clash of two launches.
    CHECK(same(Launching(Launching(start, 0, kFull), 1, kFull)));
    // A block and a step that came too early.
    for (const std::uint32_t step : {Wrestler::kBlock, Wrestler::kStepAway}) {
        SimState state = Launching(start, 0, kFull);
        state.wrestlers[1].guard = 10;
        state.wrestlers[1].step = step;
        CHECK(same(state));
    }
    // A launch that misses.
    SimState away = Launching(start, 0, kFull);
    away.wrestlers[1].position.y = Fixed::FromInt(-900);
    CHECK(same(away, 40));
}

TEST(Ridiculous, EveryLaunchIsABigOneAlsoAShortOne) {
    for (const int held : {1, 60}) {
        std::vector<SimEvent> seen;
        const SimState plain = LetGo(Alone(0), held, Rules());
        const SimState super = LetGo(Alone(), held, Rules(), &seen);
        CHECK_EQ(Count(seen, Type::kSuperLaunched), 1);
        CHECK_EQ(super.wrestlers[0].super, 1U);
        CHECK_EQ(plain.wrestlers[0].super, 0U);
        CHECK(Abs(Speed(super.wrestlers[0]) - Speed(plain.wrestlers[0]) * Rules().super_speed) < kSmall);
    }
    // And the next one as well, also after a miss.
    std::vector<SimEvent> seen;
    SimState state = Alone();
    for (int i = 0; i < 2; ++i) {
        state = Run(LetGo(state, 5, Rules(), &seen), {}, 40, Rules(), &seen);
        CHECK_EQ(state.wrestlers[0].super, 0U);
    }
    CHECK_EQ(Count(seen, Type::kSuperLaunched), 2);
    CHECK_EQ(Count(seen, Type::kMissed), 2);
}

TEST(Ridiculous, TheTimeRunsFromTheFirstLaunch) {
    SimState state = Run(Alone(360), {Stick(50, 0, true)}, 100, Rules());
    CHECK_EQ(state.wrestlers[0].ridiculous, 360U);
    state = Run(state, {}, 1, Rules());
    CHECK_EQ(state.wrestlers[0].launch, 1U);
    CHECK_EQ(state.wrestlers[0].ridiculous, 359U);
    CHECK_EQ(Run(state, {}, 100, Rules()).wrestlers[0].ridiculous, 259U);
}

TEST(Ridiculous, ItEndsWhenTheTimeIsUp) {
    std::vector<SimEvent> seen;
    SimState state = Run(Alone(30), {}, 29, Rules(), &seen);
    CHECK_EQ(Count(seen, Type::kSuperEnded), 0);
    state = Run(state, {}, 10, Rules(), &seen);
    CHECK_EQ(Count(seen, Type::kSuperEnded), 1);
    CHECK_EQ(state.wrestlers[0].ridiculous, 0U);
    LetGo(state, 60, Rules(), &seen);
    CHECK_EQ(Count(seen, Type::kLaunched), 1);
    CHECK_EQ(Count(seen, Type::kSuperLaunched), 0);
    // A launch that is on its way stays what it is.
    state = Run(LetGo(Alone(5), 3, Rules()), {}, 4, Rules());
    CHECK_EQ(state.wrestlers[0].ridiculous, 0U);
    CHECK_EQ(state.wrestlers[0].super, 1U);
}

TEST(Ridiculous, HalfNumbersGoToTheNearest) {
    SimTuning tuning = Rules();
    tuning.perfects_needed = Fixed::FromRatio(27, 10);
    tuning.super_time = Fixed::FromRatio(65, 10);
    CHECK_EQ(PerfectsNeeded(tuning), 3U);
    CHECK_EQ(RidiculousTicks(tuning), 390U);
    SimState state = Close();
    state.wrestlers[1].perfects = 1;
    state = Do(Perfect::kBlock, state, tuning);
    CHECK_EQ(state.wrestlers[1].ridiculous, 0U);
    CHECK_EQ(Do(Perfect::kBlock, state, tuning).wrestlers[1].ridiculous, 390U);
}

TEST(Ridiculous, APerfectOneDuringItDoesntCount) {
    SimState state = Close();
    state.wrestlers[1].ridiculous = 100;
    state = Do(Perfect::kBlock, state, Rules());
    CHECK_EQ(state.wrestlers[1].perfects, 0U);
    CHECK_EQ(state.wrestlers[1].ridiculous, 99U);
}

TEST(Ridiculous, ItSendsThemMuchFurtherAndCostsNoMoreGround) {
    const SimState plain = Run(Launching(Close(), 0, kFull), {}, 1, Rules());
    SimState start = Launching(Close(), 0, kFull);
    start.wrestlers[0].super = 1;
    std::vector<SimEvent> seen;
    const SimState super = Run(start, {}, 1, Rules(), &seen);
    CHECK_EQ(Count(seen, Type::kSuperHit), 1);
    const Fixed expected = Speed(plain.wrestlers[1]) * Rules().super_power;
    CHECK(Abs(Speed(super.wrestlers[1]) - expected) < kSmall);
    CHECK(super.wrestlers[0].velocity == plain.wrestlers[0].velocity);
    CHECK_EQ(super.wrestlers[0].super, 0U);
}

TEST(Ridiculous, APerfectBumpSendsAllOfItBack) {
    const Fixed tap = SimTuning().launch_tap;
    const SimState plain = Run(Launching(Launching(Close(), 0, kFull), 1, tap, 2), {}, 1, Rules());
    SimState start = Launching(Launching(Close(), 0, kFull), 1, tap, 2);
    start.wrestlers[0].super = 1;
    const SimState super = Run(start, {}, 1, Rules());
    const Fixed expected = Speed(plain.wrestlers[0]) * Rules().super_power;
    CHECK(Abs(Speed(super.wrestlers[0]) - expected) < kSmall);
    CHECK(super.wrestlers[1].velocity == plain.wrestlers[1].velocity);
}

TEST(Ridiculous, WithNoneNeededNobodyGetsIt) {
    SimState state = Close();
    std::vector<SimEvent> seen;
    for (int i = 0; i < 5; ++i) {
        state = Do(Perfect::kBlock, state, Rules(0), &seen);
    }
    CHECK_EQ(Count(seen, Type::kPerfectBlock), 5);
    CHECK_EQ(Count(seen, Type::kSuperStarted), 0);
    CHECK_EQ(state.wrestlers[1].perfects, 0U);
}

TEST(Ridiculous, WhatIsNotUsedYetStaysFromRoundToRoundAndGoesWithTheMatch) {
    SimTuning tuning = Rules();
    tuning.wins_for_two = Fixed::FromInt(2);
    tuning.countdown_time = Fixed::FromInt(1);
    SimState state = StartState();
    state.wrestlers[0].perfects = 2;
    // In use, so it ends with the round.
    state.wrestlers[0].ridiculous = 359;
    state.wrestlers[1].ridiculous = 360;
    state.wrestlers[1].out = 1;
    state.reset = 20;
    std::vector<SimEvent> seen;
    state = Run(state, {}, 20 + 60, tuning, &seen);
    CHECK_EQ(Count(seen, Type::kRoundStarted), 1);
    CHECK_EQ(Count(seen, Type::kGo), 1);
    CHECK_EQ(state.wrestlers[0].perfects, 2U);
    CHECK_EQ(state.wrestlers[0].ridiculous, 0U);
    CHECK_EQ(state.wrestlers[1].ridiculous, 360U);

    state.won_by = 1;
    state.reset = 0;
    const SimInputs yes = {Stick(0, 0, true), Stick(0, 0, true)};
    state = Run(Run(state, {}, 2, tuning), yes, 2, tuning, &seen);
    CHECK_EQ(Count(seen, Type::kRoundStarted), 2);
    CHECK_EQ(state.wrestlers[0].perfects + state.wrestlers[1].ridiculous, 0U);
}

TEST(Ridiculous, TheTimeStandsStillInAHitPauseAndForWhoeverIsOut) {
    SimState state = StartState(3);
    state.wrestlers[0].ridiculous = state.wrestlers[1].ridiculous = 50;
    state.wrestlers[0].pause = 10;
    state.wrestlers[1].out = 1;
    state = Run(state, {}, 15, Rules());
    CHECK_EQ(state.wrestlers[0].ridiculous, 45U);
    CHECK_EQ(state.wrestlers[1].ridiculous, 50U);
}
