// From the first countdown to the rematch.
#include "Match.h"
#include "Test.h"
#include "sumo/LocalMatch.h"

using namespace sumo;

namespace {

constexpr int kCountdown = 60;
constexpr int kReset = 90;
constexpr std::size_t kNobody = kMostPlayers;

// First to three, and a second of countdown.
SimTuning Rules() {
    SimTuning tuning;
    tuning.countdown_time = Fixed::FromInt(1);
    tuning.wins_needed = Fixed::FromInt(3);
    return tuning;
}

// Plays a round from the start of its countdown until everyone but the winner is out. With
// kNobody they all go in the same tick.
SimState PlayRound(SimState state, std::size_t winner, std::vector<SimEvent>* seen = nullptr) {
    CHECK_EQ(state.countdown, static_cast<std::uint32_t>(kCountdown));
    state = Run(state, {}, kCountdown, Rules(), seen);
    for (std::size_t i = 0; i < state.players; ++i) {
        if (i != winner) {
            Wrestler& wrestler = state.wrestlers[i];
            wrestler.position = Normalized(wrestler.position) * RingRadius(state.players, Rules());
            wrestler.velocity = Normalized(wrestler.position) * Fixed::FromInt(8);
            wrestler.recover = 30;
        }
    }
    state = Run(state, {}, 1, Rules(), seen);
    CHECK_EQ(state.reset, static_cast<std::uint32_t>(kReset));
    return state;
}

// The same, and on to whatever comes after the pause.
SimState PlayRoundAndPause(const SimState& state, std::size_t winner, std::vector<SimEvent>* seen = nullptr) {
    return Run(PlayRound(state, winner, seen), {}, kReset, Rules(), seen);
}

std::vector<std::uint32_t> Score(const SimState& state) {
    std::vector<std::uint32_t> score;
    for (std::size_t i = 0; i < state.players; ++i) {
        score.push_back(state.wrestlers[i].wins);
    }
    return score;
}
using Wins = std::vector<std::uint32_t>;

SimInputs Pressing(std::uint32_t players) {
    SimInputs inputs;
    for (std::size_t i = 0; i < kMostPlayers; ++i) {
        inputs[i] = Stick(0, 0, (players >> i & 1U) != 0);
    }
    return inputs;
}

SimState WonMatch() {
    SimState state = StartMatch(2, Rules());
    for (int round = 0; round < 3; ++round) {
        state = PlayRoundAndPause(state, 0);
    }
    CHECK_EQ(state.won_by, 1U);
    return state;
}

}  // namespace

TEST(Match, NobodyMovesDuringTheCountdown) {
    const SimState start = StartMatch(3, Rules());
    std::vector<SimEvent> seen;
    SimInputs inputs;
    inputs.fill(Stick(127, 0, true));
    SimState state = Run(start, inputs, kCountdown - 1, Rules(), &seen);
    CHECK(seen.empty());
    state = Run(state, inputs, 1, Rules(), &seen);
    CHECK_EQ(seen.size(), std::size_t{1});
    CHECK(seen[0].type == SimEvent::Type::kGo);
    for (std::size_t i = 0; i < 3; ++i) {
        CHECK(state.wrestlers[i].position == start.wrestlers[i].position);
        CHECK_EQ(state.wrestlers[i].charge, 0U);
    }
    state = Run(state, inputs, 1, Rules());
    CHECK_EQ(state.wrestlers[0].charge, 1U);
}

TEST(Match, TwoPlayFirstToThree) {
    for (const std::size_t player : {0U, 1U}) {
        SimState two = PlayRoundAndPause(PlayRoundAndPause(StartMatch(2, Rules()), player), player);
        CHECK_EQ(two.won_by, 0U);
        CHECK_EQ(two.wrestlers[player].wins, 2U);

        std::vector<SimEvent> seen;
        const SimState straight = PlayRound(two, player, &seen);
        CHECK_EQ(straight.won_by, player + 1);
        CHECK(seen.back().type == SimEvent::Type::kMatchWon);
        CHECK_EQ(static_cast<std::size_t>(seen.back().player), player);

        const SimState even = PlayRoundAndPause(PlayRoundAndPause(two, 1 - player), 1 - player);
        CHECK_EQ(even.won_by, 0U);
        CHECK(Score(even) == (Wins{2, 2}));
        // A round that nobody wins changes nothing, also now.
        const SimState again = PlayRoundAndPause(even, kNobody);
        CHECK_EQ(again.won_by, 0U);
        CHECK(Score(again) == (Wins{2, 2}));
        CHECK_EQ(PlayRound(again, player).won_by, player + 1);
        CHECK_EQ(PlayRound(even, 1 - player).won_by, 2 - player);
    }
}

TEST(Match, ThreeAndFourPlayToThreeAsWell) {
    SimState three = StartMatch(3, Rules());
    for (int round = 0; round < 2; ++round) {
        three = PlayRoundAndPause(three, 1);
        CHECK_EQ(three.won_by, 0U);
    }
    CHECK_EQ(PlayRound(three, 1).won_by, 2U);

    SimState state = StartMatch(4, Rules());
    for (const std::size_t winner : {0U, 1U, 2U, 3U, 0U, 1U, 2U, 3U}) {
        state = PlayRoundAndPause(state, winner);
        CHECK_EQ(state.won_by, 0U);
    }
    CHECK(Score(state) == (Wins{2, 2, 2, 2}));
    state = PlayRound(state, 2);
    CHECK_EQ(state.won_by, 3U);
    CHECK(Score(state) == (Wins{2, 2, 3, 2}));
}

TEST(Match, WithoutAGoalTheRoundsJustGoOn) {
    SimTuning tuning = Rules();
    CHECK_EQ(WinsNeeded(tuning), 3U);
    tuning.wins_needed = Fixed();
    CHECK_EQ(WinsNeeded(tuning), 0U);
    SimState state = StartMatch(2, tuning);
    state.wrestlers[0].wins = 50;
    state.countdown = 1;
    state = Run(state, {}, 1, tuning);
    state.wrestlers[1].position.x = RingRadius(2, tuning);
    state.wrestlers[1].velocity.x = Fixed::FromInt(8);
    state.wrestlers[1].recover = 30;
    state = Run(state, {}, kReset + 1, tuning);
    CHECK_EQ(state.wrestlers[0].wins, 51U);
    CHECK_EQ(state.countdown, static_cast<std::uint32_t>(kCountdown));
}

TEST(Match, TheRematchStartsWhenEveryoneHasPressedOnce) {
    const SimState won = WonMatch();
    // It waits for as long as it takes.
    CHECK_EQ(Run(won, {}, 2000, Rules()).won_by, 1U);

    std::vector<SimEvent> seen;
    SimState state = Run(won, Pressing(1), 1, Rules(), &seen);
    CHECK_EQ(state.ready, 1U);
    int ready = 0;
    for (const SimEvent& event : seen) {
        ready += event.type == SimEvent::Type::kReady ? 1 : 0;
    }
    CHECK_EQ(ready, 1);
    // One player can't answer for the other, however often they press.
    for (int i = 0; i < 5; ++i) {
        state = Run(Run(state, {}, 5, Rules()), Pressing(1), 5, Rules());
    }
    CHECK_EQ(state.ready, 1U);
    CHECK_EQ(state.won_by, 1U);
    state = Run(state, Pressing(2), 1, Rules());
    SimState expected = StartMatch(2, Rules());
    expected.tick = state.tick;
    CHECK_EQ(HashState(state), HashState(expected));
}

TEST(Match, AButtonHeldFromTheMatchIsNoAnswer) {
    SimState state = PlayRound(PlayRoundAndPause(PlayRoundAndPause(StartMatch(2, Rules()), 1), 1), 1);
    // Both press during the pause and keep holding.
    state = Run(state, Pressing(3), kReset + 100, Rules());
    CHECK_EQ(state.ready, 0U);
    CHECK_EQ(state.won_by, 2U);
    state = Run(Run(state, {}, 1, Rules()), Pressing(3), 1, Rules());
    CHECK_EQ(state.won_by, 0U);
    CHECK(Score(state) == (Wins{0, 0}));
}

// Rollback goes back to an old state and plays the ticks again.
TEST(Match, ARewindAcrossTheEndGivesTheSameMatch) {
    std::vector<SimState> states = {PlayRound(PlayRoundAndPause(StartMatch(2, Rules()), 0), 0)};
    const auto inputs = [](std::size_t tick) { return Pressing(tick % 40 < 20 ? 3U : 0U); };
    for (std::size_t tick = 0; tick < 400; ++tick) {
        states.push_back(Step(states.back(), inputs(tick), Rules()));
    }
    CHECK_EQ(states.back().won_by, 0U);
    for (const std::size_t from : {std::size_t{0}, std::size_t{85}, std::size_t{100}, std::size_t{150}}) {
        SimState state = states[from];
        for (std::size_t tick = from; tick < 400; ++tick) {
            state = Step(state, inputs(tick), Rules());
        }
        CHECK_EQ(HashState(state), HashState(states.back()));
    }
}

TEST(Match, LocalMatchStartsWithItsCountdownAndPutsPeopleOnTheirMarksAtOnce) {
    LocalMatch match(Rules(), 3);
    CHECK_EQ(match.Current().countdown, static_cast<std::uint32_t>(kCountdown));
    CHECK_EQ(match.Current().players, 3U);
    match.Restart(2);
    // Red walks out twice, and then both ask for more.
    int rounds = 0;
    const auto inputs = [](std::uint32_t tick) {
        SimInputs both = Pressing(tick % 30 < 3 ? 3U : 0U);
        both[0].move_x = -127;
        return both;
    };
    for (int frame = 0; frame < 3000; ++frame) {
        bool started = false;
        match.Advance(1000000000 / 60, inputs, [&started](const SimEvent& event) {
            started = started || event.type == SimEvent::Type::kRoundStarted;
        });
        if (started) {
            ++rounds;
            for (std::size_t i = 0; i < 2; ++i) {
                CHECK(match.ShownPosition(i) == StartState().wrestlers[i].position);
            }
        }
    }
    CHECK(rounds > 4);
}
