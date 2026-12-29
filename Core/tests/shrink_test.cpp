// The ring that gets smaller.
#include "Match.h"
#include "Test.h"
#include "sumo/KnownHashes.h"
#include "sumo/Random.h"

using namespace sumo;

namespace {

// Drops at 10, 13, 16 seconds and so on.
SimTuning Rules() {
    SimTuning tuning;
    tuning.shrink_after = Fixed::FromInt(10);
    return tuning;
}

SimState At(std::uint32_t seconds, std::uint32_t players = 2) {
    SimState state = StartState(players);
    state.clock = seconds * 60;
    return state;
}

int Count(const std::vector<SimEvent>& seen, SimEvent::Type type) {
    int count = 0;
    for (const SimEvent& event : seen) {
        count += event.type == type ? 1 : 0;
    }
    return count;
}

// The tick before the first drop, with red this far from the middle and blue in it.
SimState BeforeTheDrop(Fixed out) {
    SimState state = At(10);
    state.clock -= 1;
    state.wrestlers[0].position = {-out, {}};
    state.wrestlers[1].position = {};
    return state;
}

const Fixed kFull = SimTuning().ring_radius;
const Fixed kStep = SimTuning().shrink_step;

}  // namespace

TEST(Shrink, TheRingDropsInStepsDownToWhatStays) {
    const SimTuning tuning = Rules();
    CHECK_EQ(RingNow(At(9), tuning).radius, kFull);
    CHECK_EQ(RingNow(At(10), tuning).radius, kFull - kStep);
    CHECK_EQ(RingNow(At(12), tuning).radius, kFull - kStep);
    CHECK_EQ(RingNow(At(13), tuning).radius, kFull - kStep * Fixed::FromInt(2));
    const Ring last = RingNow(At(1000), tuning);
    CHECK_EQ(last.radius, tuning.shrink_least);
    CHECK_EQ(last.next, last.radius);
    CHECK_EQ(last.drop_in, 0U);
    CHECK(!last.warns);
    // More players get more time and more room.
    CHECK_EQ(RingNow(At(19, 4), tuning).radius, RingRadius(4, tuning));
    CHECK_EQ(RingNow(At(20, 4), tuning).radius, RingRadius(4, tuning) - kStep);
}

TEST(Shrink, WithoutATimeItStaysTheSame) {
    SimTuning tuning = Rules();
    tuning.shrink_after = Fixed();
    const Ring ring = RingNow(At(5000), tuning);
    CHECK_EQ(ring.radius, kFull);
    CHECK_EQ(ring.drop_in, 0U);
}

TEST(Shrink, EveryDropComesWithAWarning) {
    const SimTuning tuning = Rules();
    SimState state = StartState();
    std::vector<SimEvent> seen;
    std::uint32_t warned_at = 0;
    int drops = 0;
    for (int tick = 0; tick < 16 * 60; ++tick) {
        EventList events;
        const Fixed before = RingNow(state, tuning).radius;
        state = Step(state, {}, tuning, &events);
        CHECK_EQ(RingNow(state, tuning).radius < before, events.size() == 1 && events.begin()->type == SimEvent::Type::kEdgeDropped);
        for (const SimEvent& event : events) {
            if (event.type == SimEvent::Type::kEdgeWarning) {
                warned_at = state.tick;
                CHECK_EQ(event.strength, before - kStep);
                CHECK(RingNow(state, tuning).warns);
            } else {
                CHECK_EQ(state.tick - warned_at, 90U);
                CHECK_EQ(event.strength, RingNow(state, tuning).radius);
                ++drops;
            }
        }
    }
    CHECK_EQ(drops, 3);
}

TEST(Shrink, WhoeverStandsOnTheEdgeFalls) {
    const Fixed inside = kFull - kStep;
    std::vector<SimEvent> seen;
    SimState state = Run(BeforeTheDrop(inside + kSmall), {}, 1, Rules(), &seen);
    CHECK_EQ(state.wrestlers[0].out, 1U);
    CHECK_EQ(state.wrestlers[1].wins, 1U);
    CHECK_EQ(Count(seen, SimEvent::Type::kRingOut), 1);
    state = Run(BeforeTheDrop(inside - kSmall), {}, 60, Rules());
    CHECK_EQ(state.wrestlers[0].out, 0U);
    // The new edge is a rope like the old one.
    CHECK_EQ(Run(state, {Stick(-127, 0), {}}, 60, Rules()).wrestlers[0].out, 1U);
    // Neither a teeter nor the freeze after a hit helps.
    state = BeforeTheDrop(kFull);
    state.wrestlers[0].teeter = 30;
    state.wrestlers[0].save = 20;
    CHECK_EQ(Run(state, {}, 1, Rules()).wrestlers[0].out, 1U);
    state = BeforeTheDrop(kFull - kSmall);
    state.wrestlers[0].pause = 8;
    CHECK_EQ(Run(state, {}, 1, Rules()).wrestlers[0].out, 1U);
}

TEST(Shrink, WhenItWouldTakeEveryoneTheClosestToTheMiddleWins) {
    // The last drop, with two bellies side by side where only one has room.
    SimState state = At(1000);
    while (RingNow(state, Rules()).radius == Rules().shrink_least) {
        state.clock -= 1;
    }
    const Fixed half = SimTuning().belly_radius;
    state.wrestlers[0].position = {-half - kSmall, {}};
    state.wrestlers[1].position = {half, {}};
    std::vector<SimEvent> seen;
    SimState after = Run(state, {}, 1, Rules(), &seen);
    CHECK_EQ(Count(seen, SimEvent::Type::kRingOut), 1);
    CHECK_EQ(after.wrestlers[0].out, 1U);
    CHECK_EQ(after.wrestlers[1].wins, 1U);
    // Back on what is left, and there until the next round.
    after = Run(after, {}, 30, Rules());
    CHECK_EQ(after.wrestlers[1].out, 0U);
    CHECK(Length(after.wrestlers[1].position) <= Rules().shrink_least + kSmall);
    // The seat doesn't matter.
    std::swap(state.wrestlers[0].position, state.wrestlers[1].position);
    CHECK_EQ(Run(state, {}, 1, Rules()).wrestlers[0].wins, 1U);
    // Exactly as close is nobody's round.
    state.wrestlers[0].position = {-half, {}};
    state.wrestlers[1].position = {half, {}};
    after = Run(state, {}, 1, Rules());
    CHECK(after.reset > 0);
    CHECK_EQ(after.wrestlers[0].wins + after.wrestlers[1].wins, 0U);
}

TEST(Shrink, TheNextRoundHasTheWholeRingAgain) {
    SimState state = Run(BeforeTheDrop(kFull - kSmall), {}, 1, Rules());
    CHECK(state.reset > 0);
    const std::uint32_t clock = state.clock;
    state = Run(state, {}, 50, Rules());
    CHECK_EQ(state.clock, clock);
    state = Run(state, {}, 40, Rules());
    CHECK_EQ(state.reset, 0U);
    CHECK_EQ(RingNow(state, Rules()).radius, kFull);
}

// Everyone only keeps away from the others and from the rope, and never charges.
TEST(Shrink, RunningAwayStillEndsTheRound) {
    for (std::uint32_t players = 2; players <= kMostPlayers; ++players) {
        for (std::uint64_t seed = 0; seed < 30; ++seed) {
            Random random(seed, players);
            SimState state = StartState(players);
            while (state.reset == 0 && state.tick < 90 * 60) {
                const Ring ring = RingNow(state, Rules());
                const Fixed safe = (ring.warns ? ring.next : ring.radius) * Fixed::FromRatio(8, 10);
                SimInputs inputs;
                for (std::size_t i = 0; i < players; ++i) {
                    const Vec2 me = state.wrestlers[i].position;
                    Vec2 way;
                    for (std::size_t k = 0; k < players; ++k) {
                        if (k != i && state.wrestlers[k].out == 0) {
                            const Vec2 apart = me - state.wrestlers[k].position;
                            way += Normalized(apart) / Max(Length(apart), Fixed::FromRatio(1, 2));
                        }
                    }
                    if (Length(me) > safe) {
                        way = -me;
                    }
                    way = Normalized(way) * Fixed::FromInt(110);
                    inputs[i] = Stick(way.x.Raw() / Fixed::kOneRaw + static_cast<int>(random.Below(31)) - 15,
                                      way.y.Raw() / Fixed::kOneRaw + static_cast<int>(random.Below(31)) - 15);
                }
                state = Step(state, inputs, Rules());
            }
            CHECK(state.reset > 0);
            // Nobody was out before the first drop, so it was the ring that ended it.
            CHECK(state.clock >= 600);
        }
    }
}

TEST(Shrink, ARewindAcrossADropGivesTheSameRing) {
    std::vector<SimState> states = {BeforeTheDrop(Fixed::FromInt(2))};
    for (std::uint32_t tick = 0; tick < 300; ++tick) {
        states.push_back(Step(states.back(), ScriptedInputs(tick), Rules()));
    }
    for (const std::uint32_t from : {0U, 1U, 100U, 200U}) {
        SimState state = states[from];
        for (std::uint32_t tick = from; tick < 300; ++tick) {
            state = Step(state, ScriptedInputs(tick), Rules());
        }
        CHECK_EQ(HashState(state), HashState(states.back()));
    }
}
