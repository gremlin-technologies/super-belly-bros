#include <type_traits>

#include "Test.h"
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
    CHECK_EQ(HashState(state), std::uint64_t{13228467669847811648ULL});
    for (int i = 0; i < 100; ++i) {
        state = Step(state, {}, {});
    }
    CHECK_EQ(HashState(state), std::uint64_t{9724293977666232028ULL});
}
