// Three and four wrestlers, and that two are as they were.
#include <algorithm>

#include "Match.h"
#include "Test.h"
#include "sumo/KnownHashes.h"
#include "sumo/Random.h"

using namespace sumo;

namespace {

const Fixed kReach = SimTuning().belly_radius * Fixed::FromInt(2);

Vec2 At(int x, int y) { return {Fixed::FromRatio(x, 100), Fixed::FromRatio(y, 100)}; }

int Count(const std::vector<SimEvent>& seen, SimEvent::Type type) {
    return static_cast<int>(
        std::count_if(seen.begin(), seen.end(), [type](const SimEvent& event) { return event.type == type; }));
}

// The same match with the wrestlers in another order: number i is the old number order[i].
using Order = std::array<std::size_t, kMostPlayers>;

SimState Reordered(const SimState& state, const Order& order) {
    SimState result = state;
    for (std::size_t i = 0; i < kMostPlayers; ++i) {
        result.wrestlers[i] = state.wrestlers[order[i]];
        const std::uint32_t by = result.wrestlers[i].hit_by;
        const std::uint32_t passed = result.wrestlers[i].passed;
        result.wrestlers[i].passed = 0;
        for (std::size_t k = 0; k < kMostPlayers; ++k) {
            result.wrestlers[i].passed |= (passed >> order[k] & 1U) << k;
        }
        for (std::size_t k = 0; by > 0 && k < kMostPlayers; ++k) {
            if (order[k] == by - 1) {
                result.wrestlers[i].hit_by = static_cast<std::uint32_t>(k) + 1;
            }
        }
    }
    return result;
}

SimInputs Reordered(const SimInputs& inputs, const Order& order) {
    SimInputs result;
    for (std::size_t i = 0; i < kMostPlayers; ++i) {
        result[i] = inputs[order[i]];
    }
    return result;
}

// Everyone heads for the middle, and sometimes charges.
SimInputs Crowd(const SimState& state, Random& random) {
    SimInputs inputs;
    for (std::size_t i = 0; i < state.players; ++i) {
        const Vec2 way = Normalized(-state.wrestlers[i].position) * Fixed::FromInt(100);
        inputs[i] = Stick(way.x.Raw() / Fixed::kOneRaw + static_cast<int>(random.Below(55)) - 27,
                          way.y.Raw() / Fixed::kOneRaw + static_cast<int>(random.Below(55)) - 27,
                          (state.tick / 23 + i) % 3 != 0);
        if (random.Below(40) == 0) {
            inputs[i].buttons = SimInput::kGuard;
            if (random.Below(2) == 0) {
                inputs[i].move_x = inputs[i].move_y = 0;
            }
        }
    }
    return inputs;
}

Fixed WorstOverlap(const SimState& state) {
    Fixed worst;
    for (std::size_t i = 0; i < state.players; ++i) {
        for (std::size_t k = i + 1; k < state.players; ++k) {
            worst = Max(worst, kReach - Length(state.wrestlers[i].position - state.wrestlers[k].position));
        }
    }
    return worst;
}

}  // namespace

// The hash of every position in a match of two without any damage, from the version before there was
// damage and with its wobble turned off.
TEST(Group, TwoPlayTheWayTheyDidBefore) {
    SimTuning tuning;
    tuning.damage_gain = Fixed();
    SimState state = StartState();
    std::uint64_t hash = 14695981039346656037ULL;
    for (std::uint32_t tick = 0; tick < 20000; ++tick) {
        state = Step(state, ScriptedInputs(tick), tuning);
        for (std::size_t i = 0; i < 2; ++i) {
            for (const Fixed value : {state.wrestlers[i].position.x, state.wrestlers[i].position.y}) {
                hash = (hash ^ static_cast<std::uint32_t>(value.Raw())) * 1099511628211ULL;
            }
        }
    }
    CHECK_EQ(hash, 16445821860970264665ULL);
}

TEST(Group, AMatchHasTwoToFourAndTheRestStayEmpty) {
    CHECK_EQ(StartState(0).players, 2U);
    CHECK_EQ(StartState(9).players, 4U);
    SimState state = StartState();
    for (std::uint32_t tick = 0; tick < 2000; ++tick) {
        state = Step(state, ScriptedInputs(tick), {});
    }
    SimState cleared = state;
    cleared.wrestlers[2] = cleared.wrestlers[3] = Wrestler();
    CHECK_EQ(HashState(state), HashState(cleared));
}

TEST(Group, AScriptedMatchOfFourIsTheSameEverywhere) {
    SimState state = StartState(4);
    for (std::uint32_t tick = 0; tick < 600; ++tick) {
        state = Step(state, ScriptedInputs(tick), {});
    }
    CHECK_EQ(HashState(state), kScriptedMatchOfFourHash);
}

TEST(Group, EveryoneStartsInsideWithTheSameRoomAround) {
    for (std::uint32_t players = 2; players <= kMostPlayers; ++players) {
        const SimState state = StartState(players);
        const Fixed ring = RingRadius(players, {});
        CHECK_EQ(ring, SimTuning().ring_radius + SimTuning().ring_extra * Fixed::FromInt(static_cast<int>(players) - 2));
        for (std::size_t i = 0; i < players; ++i) {
            CHECK(Length(state.wrestlers[i].position) < ring - Fixed::FromInt(1));
            Fixed nearest = Fixed::FromInt(100);
            for (std::size_t k = 0; k < players; ++k) {
                nearest = k == i ? nearest : Min(nearest, Length(state.wrestlers[i].position - state.wrestlers[k].position));
            }
            CHECK(Abs(nearest - Fixed::FromRatio(435, 100)) < Fixed::FromRatio(6, 100));
        }
    }
}

TEST(Group, TheOrderOfThePlayersNeverMatters) {
    int hits = 0;
    int three_at_once = 0;
    int rounds = 0;
    int mega_hits = 0;
    int grown = 0;
    int perfect_guards = 0;
    SimTuning tuning;
    tuning.perfects_needed = Fixed::FromInt(2);
    tuning.shrink_after = Fixed::FromInt(15);
    for (std::uint32_t players = 3; players <= kMostPlayers; ++players) {
        Random random(players);
        Order order = {0, 1, 2, 3};
        SimState state = StartState(players);
        SimState other = state;
        for (int tick = 0; tick < 20000; ++tick) {
            const SimInputs inputs = Crowd(state, random);
            EventList events;
            state = Step(state, inputs, tuning, &events);
            other = Step(other, Reordered(inputs, order), tuning);
            int hit = 0;
            for (const SimEvent& event : events) {
                hit += event.type == SimEvent::Type::kBellyHit ? 1 : 0;
                mega_hits += event.type == SimEvent::Type::kMegaHit ? 1 : 0;
                perfect_guards += event.type == SimEvent::Type::kPerfectBlock ||
                                          event.type == SimEvent::Type::kPerfectDodge
                                      ? 1
                                      : 0;
                if (event.type == SimEvent::Type::kRoundStarted) {
                    // Everyone went back to their own mark, so take a new order from there.
                    ++rounds;
                    for (std::size_t i = players - 1; i > 0; --i) {
                        std::swap(order[i], order[random.Below(static_cast<std::uint32_t>(i) + 1)]);
                    }
                    other = Reordered(state, order);
                }
            }
            hits += hit;
            grown += state.wrestlers[0].grown > 0 ? 1 : 0;
            three_at_once += hit > 1 ? 1 : 0;
            if (HashState(other) != HashState(Reordered(state, order))) {
                CHECK_EQ(tick, -1);
                break;
            }
        }
    }
    CHECK(hits > 500);
    CHECK(three_at_once > 20);
    CHECK(mega_hits > 5);
    CHECK(grown > 100);
    CHECK(perfect_guards > 20);
    CHECK(rounds > 20);
}

TEST(Group, ACrowdOnOneSpotComesApart) {
    for (std::uint32_t players = 3; players <= kMostPlayers; ++players) {
        SimState state = StartState(players);
        for (Wrestler& wrestler : state.wrestlers) {
            wrestler.position = wrestler.position * Fixed::FromRatio(1, 20);
        }
        CHECK(WorstOverlap(state) > Fixed::FromInt(1));
        CHECK(WorstOverlap(Run(state, {}, 20)) < Fixed::FromRatio(1, 100));
    }
}

TEST(Group, ACrowdThatPushesTogetherStaysQuiet) {
    for (std::uint32_t players = 3; players <= kMostPlayers; ++players) {
        // Belly to belly, all pushing to the middle.
        SimState state = StartState(players);
        for (Wrestler& wrestler : state.wrestlers) {
            wrestler.position = wrestler.position * (kReach / Fixed::FromRatio(430, 100));
        }
        std::vector<SimEvent> seen;
        for (int tick = 0; tick < 600; ++tick) {
            SimInputs inputs;
            for (std::size_t i = 0; i < players; ++i) {
                const Vec2 way = Normalized(-state.wrestlers[i].position) * Fixed::FromInt(127);
                inputs[i] = Stick(way.x.Raw() / Fixed::kOneRaw, way.y.Raw() / Fixed::kOneRaw);
            }
            const SimState before = state;
            state = Run(state, inputs, 1, OpenGround(), &seen);
            CHECK(WorstOverlap(state) < Fixed::FromRatio(5, 100));
            for (std::size_t i = 0; tick > 60 && i < players; ++i) {
                CHECK(Length(state.wrestlers[i].position - before.wrestlers[i].position) < Fixed::FromRatio(5, 1000));
            }
        }
        CHECK(seen.empty());
    }
}

TEST(Group, OneBetweenTwoGetsBothHitsAtOnce) {
    // Red and green come from both sides, and blue stands between them.
    SimState state = StartState(3);
    state.wrestlers[0].position = {-kReach - Fixed::FromRatio(1, 1000), {}};
    state.wrestlers[1].position = {};
    state.wrestlers[2].position = {kReach + Fixed::FromRatio(1, 1000), {}};
    state.wrestlers[0].velocity.x = Fixed::FromInt(9);
    state.wrestlers[2].velocity.x = -Fixed::FromInt(9);
    state.wrestlers[0].launch = state.wrestlers[2].launch = 9;
    std::vector<SimEvent> seen;
    state = Run(state, {}, 1, OpenGround(), &seen);
    CHECK_EQ(Count(seen, SimEvent::Type::kBellyHit), 2);
    CHECK_EQ(state.wrestlers[1].velocity.x, Fixed());
    CHECK(state.wrestlers[1].recover > 0);
    CHECK_EQ(state.wrestlers[0].velocity.x, -state.wrestlers[2].velocity.x);
    CHECK(state.wrestlers[0].velocity.x < Fixed());
}

TEST(Group, OnlyTheOnesInAHitFreeze) {
    SimState state = StartState(3);
    state.wrestlers[0].position = {-kReach, Fixed::FromInt(2)};
    state.wrestlers[1].position = {Fixed(), Fixed::FromInt(2)};
    state.wrestlers[0].velocity.x = Fixed::FromInt(9);
    state.wrestlers[0].launch = 9;
    state.wrestlers[2].position = {Fixed(), Fixed::FromInt(-3)};
    SimInputs inputs;
    inputs[2] = Stick(0, 127);
    state = Step(state, inputs, OpenGround());
    CHECK_EQ(state.wrestlers[0].pause, state.wrestlers[1].pause);
    CHECK(state.wrestlers[0].pause > 5);
    CHECK_EQ(state.wrestlers[2].pause, 0U);
    const SimState later = Run(state, inputs, 5, OpenGround());
    CHECK(later.wrestlers[1].position == state.wrestlers[1].position);
    CHECK(later.wrestlers[2].position.y > state.wrestlers[2].position.y + Fixed::FromRatio(5, 100));
}

TEST(Group, AHitDuringTheFreezeAddsToTheFirst) {
    SimState state = StartState(3);
    state.wrestlers[1].position = {};
    state.wrestlers[1].velocity.x = Fixed::FromInt(5);
    state.wrestlers[1].pause = 8;
    state.wrestlers[1].recover = 20;
    state.wrestlers[0].position = {Fixed::FromInt(-5), Fixed::FromInt(-5)};
    state.wrestlers[2].position = {Fixed(), -kReach - Fixed::FromRatio(1, 1000)};
    state.wrestlers[2].velocity.y = Fixed::FromInt(9);
    state.wrestlers[2].launch = 9;
    state = Step(state, {}, OpenGround());
    CHECK_EQ(state.wrestlers[1].velocity.x, Fixed::FromInt(5));
    CHECK(state.wrestlers[1].velocity.y > Fixed::FromInt(5));
    CHECK_EQ(state.wrestlers[1].hit_by, 3U);
    CHECK_EQ(state.wrestlers[1].pause, state.wrestlers[2].pause);
}

TEST(Group, TheLastOneStandingWins) {
    SimState state = StartState(4);
    const auto throw_out = [&state](std::size_t player) {
        state.wrestlers[player].position = {Fixed(), RingRadius(4, {})};
        state.wrestlers[player].velocity = {Fixed(), Fixed::FromInt(8)};
        state.wrestlers[player].recover = 20;
        state = Step(state, {}, {});
        CHECK_EQ(state.wrestlers[player].out, 1U);
    };
    throw_out(1);
    CHECK_EQ(state.reset, 0U);
    // Whoever is out is in nobody's way, and doesn't come back.
    state.wrestlers[1].position = state.wrestlers[0].position;
    state.wrestlers[1].velocity = {};
    std::vector<SimEvent> seen;
    state = Run(state, {}, 60, {}, &seen);
    CHECK(seen.empty());
    CHECK(state.wrestlers[0].position == StartState(4).wrestlers[0].position);
    throw_out(3);
    CHECK_EQ(state.reset, 0U);
    throw_out(0);
    CHECK(state.reset > 0);
    CHECK_EQ(state.wrestlers[2].wins, 1U);
    state = Run(state, {}, 90);
    CHECK_EQ(state.players, 4U);
    CHECK_EQ(state.wrestlers[2].wins, 1U);
    CHECK_EQ(state.wrestlers[0].wins + state.wrestlers[1].wins + state.wrestlers[3].wins, 0U);
    for (const Wrestler& wrestler : state.wrestlers) {
        CHECK_EQ(wrestler.out, 0U);
    }
}

TEST(Group, WhenTheLastTwoGoTogetherNobodyWins) {
    SimState state = StartState(3);
    state.wrestlers[1].out = 1;
    for (const std::size_t player : {0U, 2U}) {
        const Fixed side = Fixed::FromInt(player == 0 ? -1 : 1);
        state.wrestlers[player].position = {RingRadius(3, {}) * side, {}};
        state.wrestlers[player].velocity = {Fixed::FromInt(8) * side, {}};
        state.wrestlers[player].recover = 20;
    }
    state = Step(state, {}, {});
    CHECK(state.reset > 0);
    for (const Wrestler& wrestler : state.wrestlers) {
        CHECK_EQ(wrestler.wins, 0U);
    }
}

TEST(Group, WhoeverHitThemLastGetsTheCredit) {
    SimState state = StartState(4);
    state.wrestlers[3].position = {RingRadius(4, {}) - Fixed::FromInt(1), {}};
    state.wrestlers[2].position = {RingRadius(4, {}) - Fixed::FromInt(1) - kReach, {}};
    state.wrestlers[2].velocity.x = SimTuning().launch_full;
    state.wrestlers[2].launch = 9;
    std::vector<SimEvent> seen;
    state = Run(state, {}, 60, {}, &seen);
    CHECK_EQ(Count(seen, SimEvent::Type::kRingOut), 1);
    for (const SimEvent& event : seen) {
        if (event.type == SimEvent::Type::kRingOut) {
            CHECK_EQ(static_cast<int>(event.player), 3);
            CHECK_EQ(static_cast<int>(event.other), 2);
        } else if (event.type == SimEvent::Type::kBellyHit) {
            CHECK_EQ(static_cast<int>(event.player), 2);
            CHECK_EQ(static_cast<int>(event.other), 3);
        }
    }
    // Walking out is nobody's credit.
    seen.clear();
    Run(StartState(3), {Stick(-127, 0), {}, {}}, 200, {}, &seen);
    CHECK_EQ(Count(seen, SimEvent::Type::kRingOut), 1);
    for (const SimEvent& event : seen) {
        CHECK(event.type != SimEvent::Type::kRingOut || event.other == SimEvent::kNobody);
    }
}

TEST(Group, ALaunchGoesForTheRightOne) {
    const auto launch = [](const SimState& start, const SimInput& stick) {
        const SimState state = Run(start, {Stick(0, 0, true)}, 5, OpenGround());
        return Normalized(Run(state, {stick}, 1, OpenGround()).wrestlers[0].velocity);
    };
    const auto way = [](const SimState& state, std::size_t to) {
        return Normalized(state.wrestlers[to].position - state.wrestlers[0].position);
    };
    SimState state = StartState(4);
    state.wrestlers[0].position = {};
    state.wrestlers[1].position = At(400, 0);
    state.wrestlers[2].position = At(300, 160);
    state.wrestlers[3].position = At(-200, 0);
    // Without a stick: the nearest, but not someone who is out.
    CHECK(Length(launch(state, Stick(0, 0)) - way(state, 3)) < kSmall);
    state.wrestlers[3].out = 1;
    CHECK(Length(launch(state, Stick(0, 0)) - way(state, 2)) < kSmall);
    // With one: bent toward whoever is closest to the line, and not toward the nearer one.
    CHECK(Length(launch(state, Stick(127, 0)) - way(state, 1)) < kSmall);
    CHECK(launch(state, Stick(120, 40)).y > Normalized({Fixed::FromInt(120), Fixed::FromInt(40)}).y);
    // On the marks, letting go without a stick picks everyone exactly once.
    for (std::uint32_t players = 3; players <= kMostPlayers; ++players) {
        std::array<int, kMostPlayers> picked{};
        const SimState start = StartState(players);
        SimInputs hold;
        hold.fill(Stick(0, 0, true));
        const SimState after = Run(Run(start, hold, 5), {}, 1);
        for (std::size_t i = 0; i < players; ++i) {
            for (std::size_t k = 0; k < players; ++k) {
                const Vec2 to = Normalized(start.wrestlers[k].position - start.wrestlers[i].position);
                picked[k] += k != i && Length(Normalized(after.wrestlers[i].velocity) - to) < kSmall ? 1 : 0;
            }
        }
        for (std::size_t i = 0; i < players; ++i) {
            CHECK_EQ(picked[i], 1);
        }
    }
}

TEST(Group, OddTuningDoesntBreakTheMath) {
    for (const Fixed value : {Fixed::Max(), Fixed()}) {
        SimTuning tuning;
        VisitTuning(tuning, [value](const char*, Fixed& each) { each = value; });
        SimState state = StartState(4);
        for (std::uint32_t tick = 0; tick < 2000; ++tick) {
            state = Step(state, GuardedInputs(tick), tuning);
        }
        CHECK_EQ(state.tick, 2000U);
    }
}
