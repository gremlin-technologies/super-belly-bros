#include "Test.h"
#include "sumo/KnownHashes.h"
#include "sumo/LocalMatch.h"

using namespace sumo;

namespace {

constexpr std::int64_t kSecond = 1000000000;

// Ten seconds at a steady frame rate. Frame lengths are whole nanoseconds that add up
// to exactly ten seconds.
LocalMatch PlayTenSeconds(std::int64_t frames_per_second) {
    LocalMatch match;
    for (std::int64_t frame = 0; frame < 10 * frames_per_second; ++frame) {
        const std::int64_t starts = frame * kSecond / frames_per_second;
        const std::int64_t ends = (frame + 1) * kSecond / frames_per_second;
        match.Advance(ends - starts, ScriptedInputs);
    }
    return match;
}

}  // namespace

TEST(LocalMatch, TheFrameRateNeverChangesTheMatch) {
    for (const std::int64_t rate : {30, 60, 144, 7919}) {
        const LocalMatch match = PlayTenSeconds(rate);
        CHECK_EQ(match.Current().tick, 600U);
        CHECK_EQ(HashState(match.Current()), kScriptedMatchHash);
    }
}

TEST(LocalMatch, ALongStallRunsAFewTicksAndMovesOn) {
    LocalMatch match;
    CHECK_EQ(match.Advance(10 * kSecond, ScriptedInputs), TickClock::kMostTicksWaiting - 1);
    CHECK_EQ(match.Advance(INT64_MAX, ScriptedInputs), TickClock::kMostTicksWaiting);
    CHECK_EQ(match.Advance(-kSecond, ScriptedInputs), 0);
}

TEST(LocalMatch, ShownPositionsMoveSmoothlyBetweenTicks) {
    LocalMatch match;
    const auto walk = [](std::uint32_t) {
        SimInputs inputs;
        inputs[0].move_y = 127;
        return inputs;
    };
    // Get up to speed, then compare eight equal steps inside and across ticks.
    for (int frame = 0; frame < 240; ++frame) {
        match.Advance(kSecond / 240, walk);
    }
    Fixed last = match.ShownPosition(0).y;
    for (int frame = 0; frame < 8; ++frame) {
        match.Advance(kSecond / 240, walk);
        const Fixed now = match.ShownPosition(0).y;
        const Fixed moved = now - last;
        CHECK(moved > Fixed::FromRatio(16, 1000));
        CHECK(moved < Fixed::FromRatio(19, 1000));
        last = now;
    }
}

TEST(LocalMatch, PassesOnEveryEventOnce) {
    int hits = 0;
    LocalMatch match;
    while (match.Current().tick < 600) {
        match.Advance(kSecond / 144, ScriptedInputs, [&hits](const SimEvent& event) {
            hits += event.type == SimEvent::Type::kBellyHit ? 1 : 0;
        });
    }
    CHECK_EQ(HashState(match.Current()), kScriptedMatchHash);
    // The same count as the separate Python version of the rules.
    CHECK_EQ(hits, 7);
}

TEST(LocalMatch, ANewRoundStartsOnTheMarksWithoutASlide) {
    LocalMatch match;
    int rounds = 0;
    bool started = false;
    while (rounds < 3) {
        match.Advance(kSecond / 240, ScriptedInputs,
                      [&started](const SimEvent& event) { started = event.type == SimEvent::Type::kRoundStarted; });
        if (started) {
            started = false;
            ++rounds;
            for (std::size_t player = 0; player < kPlayerCount; ++player) {
                CHECK(match.ShownPosition(player) == StartState().wrestlers[player].position);
            }
        }
    }
}
