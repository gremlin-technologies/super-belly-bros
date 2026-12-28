#include <type_traits>

#include "Test.h"
#include "sumo/KnownHashes.h"
#include "sumo/Sim.h"

using namespace sumo;

TEST(Sim, StartsOnTheMarks) {
    const SimState state = StartState();
    CHECK_EQ(state.tick, 0U);
    CHECK_EQ(state.wrestlers[0].position.x, -state.wrestlers[1].position.x);
    CHECK(state.wrestlers[0].position.x < Fixed());
    CHECK_EQ(state.wrestlers[0].position.y, Fixed());
}

TEST(Sim, StepCountsTicksAndLeavesItsInputAlone) {
    const SimState start = StartState();
    SimState state = start;
    for (int i = 0; i < 600; ++i) {
        state = Step(state, {}, {});
    }
    CHECK_EQ(state.tick, 600U);
    CHECK_EQ(start.tick, 0U);
}

// SimState has no padding, so its size is the sum of its fields. If this fails after you
// add a field, add the field to VisitFields.
TEST(Sim, VisitsEveryField) {
    static_assert(std::has_unique_object_representations_v<SimState>);
    const SimState state = StartState();
    std::size_t bytes = 0;
    VisitFields(state, [&bytes](const auto& field) { bytes += sizeof(field); });
    CHECK_EQ(bytes, sizeof(SimState));
}

TEST(Sim, HashSeesEveryField) {
    const SimState start = StartState();
    const std::uint64_t original = HashState(start);
    std::size_t field_count = 0;
    VisitFields(start, [&field_count](const auto&) { ++field_count; });
    for (std::size_t target = 0; target < field_count; ++target) {
        SimState state = start;
        std::size_t index = 0;
        VisitFields(state, [&index, target](auto& field) {
            if (index++ == target) {
                if constexpr (std::is_same_v<std::decay_t<decltype(field)>, Fixed>) {
                    field += Fixed::FromRaw(1);
                } else {
                    field += 1;
                }
            }
        });
        CHECK(HashState(state) != original);
    }
}

// Fixed numbers, worked out separately in Python, so a compiler or machine that hashes
// differently is caught.
TEST(Sim, HashIsTheSameEverywhere) {
    SimState state = StartState();
    CHECK_EQ(HashState(state), kStartHash);
    for (int i = 0; i < 100; ++i) {
        state = Step(state, {}, {});
    }
    CHECK_EQ(HashState(state), kHundredIdleTicksHash);
}

TEST(Sim, AScriptedMatchIsTheSameEverywhere) {
    SimState state = StartState();
    for (std::uint32_t tick = 0; tick < 600; ++tick) {
        state = Step(state, ScriptedInputs(tick), {});
    }
    CHECK_EQ(HashState(state), kScriptedMatchHash);
}

namespace {

SimInput Stick(int x, int y) {
    SimInput input;
    input.move_x = static_cast<std::int8_t>(x);
    input.move_y = static_cast<std::int8_t>(y);
    return input;
}

SimState Run(SimState state, const SimInputs& inputs, int ticks) {
    for (int i = 0; i < ticks; ++i) {
        state = Step(state, inputs, {});
    }
    return state;
}

// A ring too big to matter, for tests about walking.
SimTuning OpenGround() {
    SimTuning tuning;
    tuning.ring_radius = Fixed::FromInt(1000);
    return tuning;
}

constexpr Fixed kSmall = Fixed::FromRatio(1, 100);

}  // namespace

TEST(Sim, EachStickMovesItsOwnWrestler) {
    const SimState start = StartState();
    const SimState state = Run(start, {Stick(0, 127), Stick(0, -127)}, 30);
    CHECK(state.wrestlers[0].position.y > start.wrestlers[0].position.y);
    CHECK(state.wrestlers[1].position.y < start.wrestlers[1].position.y);
    CHECK_EQ(state.wrestlers[0].position.x, start.wrestlers[0].position.x);
    CHECK_EQ(state.wrestlers[1].position.x, start.wrestlers[1].position.x);
}

TEST(Sim, WalksUpToWalkSpeedInEveryDirection) {
    const SimTuning tuning = OpenGround();
    for (const SimInput stick : {Stick(127, 0), Stick(0, -127), Stick(127, 127), Stick(-128, 90)}) {
        SimState state = StartState();
        for (int i = 0; i < 300; ++i) {
            state = Step(state, {stick, {}}, tuning);
            CHECK(Length(state.wrestlers[0].velocity) <= tuning.walk_speed + Fixed::FromRaw(2));
        }
        CHECK(Length(state.wrestlers[0].velocity) > tuning.walk_speed - kSmall);
    }
}

TEST(Sim, HalfAStickIsHalfTheSpeed) {
    const SimTuning tuning = OpenGround();
    SimState state = StartState();
    for (int i = 0; i < 300; ++i) {
        state = Step(state, {Stick(64, 0), {}}, tuning);
    }
    const Fixed expected = tuning.walk_speed * Fixed::FromRatio(64, 127);
    CHECK(Abs(state.wrestlers[0].velocity.x - expected) < kSmall);
}

TEST(Sim, SlidesToAStopWhenTheStickIsLetGo) {
    const SimState moving = Run(StartState(), {Stick(127, 0), {}}, 30);
    const SimState just_after = Step(moving, {}, {});
    CHECK(just_after.wrestlers[0].velocity.x > Fixed::FromInt(3));
    const SimState later = Run(moving, {}, 120);
    CHECK(Abs(later.wrestlers[0].velocity.x) < kSmall);
    CHECK_EQ(Run(later, {}, 60).wrestlers[0].position.x, later.wrestlers[0].position.x);
}

TEST(Sim, LeftmostStickIsTheSameAsMinus127) {
    CHECK_EQ(HashState(Run(StartState(), {Stick(-128, 0), Stick(0, -128)}, 60)),
             HashState(Run(StartState(), {Stick(-127, 0), Stick(0, -127)}, 60)));
}

// Neither side of the screen has an edge.
TEST(Sim, MirroredSticksGiveAMirroredMatch) {
    SimState state = StartState();
    for (int i = 0; i < 600; ++i) {
        const int x = (i * 37) % 255 - 127;
        const int y = (i * 91) % 255 - 127;
        state = Step(state, {Stick(x, y), Stick(-x, -y)}, {});
        CHECK(state.wrestlers[0].position == -state.wrestlers[1].position);
        CHECK(state.wrestlers[0].velocity == -state.wrestlers[1].velocity);
    }
}

TEST(Sim, TheRopeStopsAWalkerWhoCanStillSlideAlongIt) {
    const SimTuning tuning;
    SimState state = StartState();
    for (int i = 0; i < 300; ++i) {
        state = Step(state, {Stick(-127, 40), {}}, tuning);
        // A direction is rounded to half a step per axis, and the radius multiplies that.
        CHECK(Length(state.wrestlers[0].position) <= tuning.ring_radius + Fixed::FromRaw(5));
    }
    CHECK(state.wrestlers[0].position.y > Fixed::FromInt(1));
    CHECK(Length(state.wrestlers[0].position) > tuning.ring_radius - kSmall);
}

// Odd tuning must not break the math.
TEST(Sim, SurvivesOddTuning) {
    SimTuning tuning;
    tuning.walk_speed = Fixed::Max();
    tuning.grip = Fixed::Max();
    tuning.ring_radius = Fixed();
    SimState state = StartState();
    for (int i = 0; i < 100; ++i) {
        state = Step(state, {Stick(127, 127), Stick(-127, 3)}, tuning);
    }
    CHECK(state.wrestlers[0].position == Vec2{});
}
