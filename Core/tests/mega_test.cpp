// Mega belly: three perfect blocks, dodges or bumps, and then every launch is a huge one.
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
    const std::uint32_t mega = state.wrestlers[1].mega;
    state = Launching(Close(), 0, kFull);
    state.wrestlers[0].perfects = perfects[0];
    state.wrestlers[1].perfects = perfects[1];
    state.wrestlers[1].mega = mega;
    if (what == Perfect::kBump) {
        state = Launching(state, 1, SimTuning().launch_tap, 2);
    } else {
        state.wrestlers[1].guard = 1;
        state.wrestlers[1].step = what == Perfect::kBlock ? Wrestler::kBlock : Wrestler::kStepAway;
    }
    return Run(state, {}, 1, tuning, seen);
}

// Nobody near enough to matter, and red in the middle of a mega belly.
SimState Alone(std::uint32_t mega = 200) {
    SimState state = RedAlone();
    state.wrestlers[0].mega = mega;
    return state;
}

SimState LetGo(SimState state, int held, const SimTuning& tuning, std::vector<SimEvent>* seen = nullptr) {
    return Run(Run(state, {Stick(0, 0, true)}, held, tuning, seen), {}, 1, tuning, seen);
}

}  // namespace

TEST(Mega, ThreePerfectsOfAnyKindStartIt) {
    for (const Perfect last : {Perfect::kBlock, Perfect::kDodge, Perfect::kBump}) {
        std::vector<SimEvent> seen;
        SimState state = Do(Perfect::kDodge, Close(), Rules(), &seen);
        CHECK_EQ(state.wrestlers[1].perfects, 1U);
        state = Do(Perfect::kBump, state, Rules(), &seen);
        CHECK_EQ(state.wrestlers[1].perfects, 2U);
        CHECK_EQ(state.wrestlers[1].mega, 0U);
        CHECK_EQ(Count(seen, Type::kMegaStarted), 0);
        state = Do(last, state, Rules(), &seen);
        CHECK_EQ(Count(seen, Type::kMegaStarted), 1);
        CHECK_EQ(state.wrestlers[1].perfects, 0U);
        CHECK_EQ(state.wrestlers[1].mega, 360U);
        CHECK_EQ(state.wrestlers[0].perfects + state.wrestlers[0].mega, 0U);
    }
}

TEST(Mega, NothingElseCounts) {
    SimState start = Close();
    start.wrestlers[0].perfects = start.wrestlers[1].perfects = 2;
    const auto same = [&start](SimState state, int ticks = 1) {
        for (Wrestler& wrestler : state.wrestlers) {
            wrestler.perfects = wrestler.out == 0 ? start.wrestlers[0].perfects : 0;
        }
        std::vector<SimEvent> seen;
        const SimState after = Run(state, {}, ticks, Rules(), &seen);
        CHECK_EQ(Count(seen, Type::kMegaStarted), 0);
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

TEST(Mega, EveryLaunchIsABigOneAlsoAShortOne) {
    for (const int held : {1, 60}) {
        std::vector<SimEvent> seen;
        const SimState plain = LetGo(Alone(0), held, Rules());
        const SimState mega = LetGo(Alone(), held, Rules(), &seen);
        CHECK_EQ(Count(seen, Type::kMegaLaunched), 1);
        CHECK_EQ(mega.wrestlers[0].mega_launch, 1U);
        CHECK_EQ(plain.wrestlers[0].mega_launch, 0U);
        CHECK(Abs(Speed(mega.wrestlers[0]) - Speed(plain.wrestlers[0]) * Rules().mega_speed) < kSmall);
    }
    // And the next one as well, also after a miss.
    std::vector<SimEvent> seen;
    SimState state = Alone();
    for (int i = 0; i < 2; ++i) {
        state = Run(LetGo(state, 5, Rules(), &seen), {}, 40, Rules(), &seen);
        CHECK_EQ(state.wrestlers[0].mega_launch, 0U);
    }
    CHECK_EQ(Count(seen, Type::kMegaLaunched), 2);
    CHECK_EQ(Count(seen, Type::kMissed), 2);
}

TEST(Mega, TheTimeRunsFromTheFirstLaunch) {
    SimState state = Run(Alone(360), {Stick(50, 0, true)}, 100, Rules());
    CHECK_EQ(state.wrestlers[0].mega, 360U);
    state = Run(state, {}, 1, Rules());
    CHECK_EQ(state.wrestlers[0].launch, 1U);
    CHECK_EQ(state.wrestlers[0].mega, 359U);
    CHECK_EQ(Run(state, {}, 100, Rules()).wrestlers[0].mega, 259U);
}

TEST(Mega, ItEndsWhenTheTimeIsUp) {
    std::vector<SimEvent> seen;
    SimState state = Run(Alone(30), {}, 29, Rules(), &seen);
    CHECK_EQ(Count(seen, Type::kMegaEnded), 0);
    state = Run(state, {}, 10, Rules(), &seen);
    CHECK_EQ(Count(seen, Type::kMegaEnded), 1);
    CHECK_EQ(state.wrestlers[0].mega, 0U);
    LetGo(state, 60, Rules(), &seen);
    CHECK_EQ(Count(seen, Type::kLaunched), 1);
    CHECK_EQ(Count(seen, Type::kMegaLaunched), 0);
    // A launch that is on its way stays what it is.
    state = Run(LetGo(Alone(5), 3, Rules()), {}, 4, Rules());
    CHECK_EQ(state.wrestlers[0].mega, 0U);
    CHECK_EQ(state.wrestlers[0].mega_launch, 1U);
}

TEST(Mega, HalfNumbersGoToTheNearest) {
    SimTuning tuning = Rules();
    tuning.perfects_needed = Fixed::FromRatio(27, 10);
    tuning.mega_time = Fixed::FromRatio(65, 10);
    CHECK_EQ(PerfectsNeeded(tuning), 3U);
    CHECK_EQ(MegaTicks(tuning), 390U);
    SimState state = Close();
    state.wrestlers[1].perfects = 1;
    state = Do(Perfect::kBlock, state, tuning);
    CHECK_EQ(state.wrestlers[1].mega, 0U);
    CHECK_EQ(Do(Perfect::kBlock, state, tuning).wrestlers[1].mega, 390U);
}

TEST(Mega, APerfectOneDuringItDoesntCount) {
    SimState state = Close();
    state.wrestlers[1].mega = 100;
    state = Do(Perfect::kBlock, state, Rules());
    CHECK_EQ(state.wrestlers[1].perfects, 0U);
    CHECK_EQ(state.wrestlers[1].mega, 99U);
}

TEST(Mega, ItSendsThemMuchFurtherAndCostsNoMoreGround) {
    const SimState plain = Run(Launching(Close(), 0, kFull), {}, 1, Rules());
    SimState start = Launching(Close(), 0, kFull);
    start.wrestlers[0].mega_launch = 1;
    std::vector<SimEvent> seen;
    const SimState mega = Run(start, {}, 1, Rules(), &seen);
    CHECK_EQ(Count(seen, Type::kMegaHit), 1);
    const Fixed expected = Speed(plain.wrestlers[1]) * Rules().mega_power;
    CHECK(Abs(Speed(mega.wrestlers[1]) - expected) < kSmall);
    CHECK(mega.wrestlers[0].velocity == plain.wrestlers[0].velocity);
    CHECK_EQ(mega.wrestlers[0].mega_launch, 0U);
}

TEST(Mega, APerfectBumpSendsAllOfItBack) {
    const Fixed tap = SimTuning().launch_tap;
    const SimState plain = Run(Launching(Launching(Close(), 0, kFull), 1, tap, 2), {}, 1, Rules());
    SimState start = Launching(Launching(Close(), 0, kFull), 1, tap, 2);
    start.wrestlers[0].mega_launch = 1;
    const SimState mega = Run(start, {}, 1, Rules());
    const Fixed expected = Speed(plain.wrestlers[0]) * Rules().mega_power;
    CHECK(Abs(Speed(mega.wrestlers[0]) - expected) < kSmall);
    CHECK(mega.wrestlers[1].velocity == plain.wrestlers[1].velocity);
}

TEST(Mega, WithNoneNeededNobodyGetsIt) {
    SimState state = Close();
    std::vector<SimEvent> seen;
    for (int i = 0; i < 5; ++i) {
        state = Do(Perfect::kBlock, state, Rules(0), &seen);
    }
    CHECK_EQ(Count(seen, Type::kPerfectBlock), 5);
    CHECK_EQ(Count(seen, Type::kMegaStarted), 0);
    CHECK_EQ(state.wrestlers[1].perfects, 0U);
}

TEST(Mega, WhatIsNotUsedYetStaysFromRoundToRoundAndGoesWithTheMatch) {
    SimTuning tuning = Rules();
    tuning.wins_for_two = Fixed::FromInt(2);
    tuning.countdown_time = Fixed::FromInt(1);
    SimState state = StartState();
    state.wrestlers[0].perfects = 2;
    // In use, so it ends with the round.
    state.wrestlers[0].mega = 359;
    state.wrestlers[1].mega = 360;
    state.wrestlers[1].out = 1;
    state.reset = 20;
    std::vector<SimEvent> seen;
    state = Run(state, {}, 20 + 60, tuning, &seen);
    CHECK_EQ(Count(seen, Type::kRoundStarted), 1);
    CHECK_EQ(Count(seen, Type::kGo), 1);
    CHECK_EQ(state.wrestlers[0].perfects, 2U);
    CHECK_EQ(state.wrestlers[0].mega, 0U);
    CHECK_EQ(state.wrestlers[1].mega, 360U);

    state.won_by = 1;
    state.reset = 0;
    const SimInputs yes = {Stick(0, 0, true), Stick(0, 0, true)};
    state = Run(Run(state, {}, 2, tuning), yes, 2, tuning, &seen);
    CHECK_EQ(Count(seen, Type::kRoundStarted), 2);
    CHECK_EQ(state.wrestlers[0].perfects + state.wrestlers[1].mega, 0U);
}

TEST(Mega, TheTimeStandsStillInAHitPauseAndForWhoeverIsOut) {
    SimState state = StartState(3);
    state.wrestlers[0].mega = state.wrestlers[1].mega = 50;
    state.wrestlers[0].pause = 10;
    state.wrestlers[1].out = 1;
    state = Run(state, {}, 15, Rules());
    CHECK_EQ(state.wrestlers[0].mega, 45U);
    CHECK_EQ(state.wrestlers[1].mega, 50U);
}

TEST(Mega, TheyGrowSoftlyAndShrinkBack) {
    const SimTuning tuning = Rules();
    const Fixed one = Fixed::FromInt(1);
    CHECK_EQ(MegaSize(Wrestler(), tuning), one);
    CHECK_EQ(BellyReach(Wrestler(), tuning), tuning.belly_radius);

    SimState state = Alone(40);
    std::vector<Fixed> sizes = {one};
    for (int tick = 0; tick < 80; ++tick) {
        state = Run(state, {}, 1, tuning);
        sizes.push_back(MegaSize(state.wrestlers[0], tuning));
    }
    // A quarter of a second to get there, and just as long to get back once the time is up.
    CHECK(sizes[14] < tuning.mega_size);
    CHECK_EQ(sizes[15], tuning.mega_size);
    CHECK_EQ(sizes[39], tuning.mega_size);
    CHECK(sizes[40] < tuning.mega_size);
    CHECK(sizes[53] > one);
    CHECK_EQ(sizes[54], one);
    for (std::size_t i = 1; i < 54; ++i) {
        CHECK(i <= 39 ? sizes[i] >= sizes[i - 1] : sizes[i] <= sizes[i - 1]);
        // Never a jump, and the first and the last of it are the slowest.
        CHECK(Abs(sizes[i] - sizes[i - 1]) < Fixed::FromRatio(4, 100));
    }
    CHECK(sizes[1] - one < Fixed::FromRatio(1, 100));
    CHECK_EQ(MegaSize(state.wrestlers[1], tuning), one);
}

TEST(Mega, SizesOutsideTheRangeStillWork) {
    SimTuning tuning = Rules();
    tuning.mega_grow = Fixed();
    SimState state = Run(Alone(5), {}, 1, tuning);
    CHECK_EQ(MegaSize(state.wrestlers[0], tuning), tuning.mega_size);
    CHECK_EQ(MegaSize(Run(state, {}, 5, tuning).wrestlers[0], tuning), Fixed::FromInt(1));
    // Someone shortens it while they are big.
    state.wrestlers[0].grown = 500;
    CHECK_EQ(MegaSize(state.wrestlers[0], tuning), tuning.mega_size);
    tuning.mega_size = Fixed::FromInt(1);
    CHECK_EQ(BellyReach(state.wrestlers[0], tuning), tuning.belly_radius);
}

TEST(Mega, ABigBellyReachesFurtherOnEitherSide) {
    const SimTuning tuning = Rules();
    const Fixed bigger = tuning.belly_radius * (tuning.mega_size - Fixed::FromInt(1));
    for (std::size_t big = 0; big < 2; ++big) {
        for (const bool touches : {true, false}) {
            // Red launches from where only a big belly is close enough.
            SimState state = Launching(Close(), 0, kFull);
            state.wrestlers[1].position.x += touches ? bigger : bigger + Fixed::FromRatio(2, 10);
            state.wrestlers[big].mega = 300;
            state.wrestlers[big].grown = 15;
            std::vector<SimEvent> seen;
            const SimState after = Run(state, {}, 1, tuning, &seen);
            CHECK_EQ(Count(seen, Type::kBellyHit), touches ? 1 : 0);
            if (touches) {
                // The bellies met at the end of both of them.
                for (const SimEvent& event : seen) {
                    if (event.type == Type::kBellyHit) {
                        const Fixed red = event.position.x - after.wrestlers[0].position.x;
                        CHECK(Abs(red - BellyReach(state.wrestlers[0], tuning)) < Fixed::FromRatio(5, 100));
                    }
                }
            }
        }
    }
}

TEST(Mega, GrowingNextToSomeoneOnlyPushesThem) {
    const SimTuning tuning = Rules();
    SimState state = Close();
    state.wrestlers[0].mega = MegaTicks(tuning);
    std::vector<SimEvent> seen;
    state = Run(state, {}, 20, tuning, &seen);
    CHECK_EQ(seen.size(), std::size_t{0});
    const Fixed apart = Length(state.wrestlers[1].position - state.wrestlers[0].position);
    CHECK(Abs(apart - tuning.belly_radius - BellyReach(state.wrestlers[0], tuning)) < kSmall);
    CHECK(Speed(state.wrestlers[1]) < kSmall);
    // Both give way as much.
    CHECK(Abs(state.wrestlers[0].position.x + state.wrestlers[1].position.x) < kSmall);
}

TEST(Mega, TheSizeWaitsInAHitPauseAndGoesWithTheRound) {
    const SimTuning tuning = Rules();
    SimState state = Alone();
    state.wrestlers[0].pause = 10;
    CHECK_EQ(Run(state, {}, 10, tuning).wrestlers[0].grown, 0U);
    CHECK_EQ(Run(state, {}, 12, tuning).wrestlers[0].grown, 2U);

    // One that nobody used yet stays, and so does its size.
    state = StartState();
    state.wrestlers[0].mega = MegaTicks(tuning);
    state.wrestlers[1].mega = 100;
    state.wrestlers[0].grown = state.wrestlers[1].grown = 15;
    state.wrestlers[1].out = 1;
    state.reset = 1;
    state = Run(state, {}, 1, tuning);
    CHECK_EQ(MegaSize(state.wrestlers[0], tuning), tuning.mega_size);
    CHECK_EQ(MegaSize(state.wrestlers[1], tuning), Fixed::FromInt(1));
}

TEST(Mega, ABigBellyIsHarderToGetPast) {
    // Blue steps out of the way of a launch that only just reaches them.
    const SimTuning tuning = Rules();
    for (const bool big : {false, true}) {
        SimState state = Launching(Close(), 0, kFull, 1);
        state.wrestlers[0].position.x -= Fixed::FromInt(1);
        state.wrestlers[1].position.y = tuning.belly_radius * Fixed::FromRatio(215, 100);
        state.wrestlers[0].mega = big ? 300 : 0;
        state.wrestlers[0].grown = big ? 15 : 0;
        SimInput tap = Stick(0, -127);
        tap.buttons = SimInput::kGuard;
        CHECK_EQ(Run(state, {SimInput(), tap}, 1, tuning).wrestlers[1].step, big ? Wrestler::kStepAway : Wrestler::kStep);
    }
}
