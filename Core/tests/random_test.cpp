#include "Test.h"
#include "sumo/Random.h"

using sumo::Fixed;
using sumo::Random;

// The first numbers of PCG32's published demo, seed 42 and stream 54.
TEST(Random, MatchesTheReference) {
    Random random(42, 54);
    CHECK_EQ(random.Next(), 0xa15c02b7U);
    CHECK_EQ(random.Next(), 0x7b47f409U);
    CHECK_EQ(random.Next(), 0xba1d3330U);
    CHECK_EQ(random.Next(), 0x83d2f293U);
    CHECK_EQ(random.Next(), 0xbfa4784bU);
    CHECK_EQ(random.Next(), 0xcbed606eU);
}

TEST(Random, StaysInRange) {
    Random random(1);
    int seen[6] = {};
    for (int i = 0; i < 6000; ++i) {
        const std::uint32_t value = random.Below(6);
        CHECK(value < 6);
        ++seen[value];
    }
    for (const int count : seen) {
        CHECK(count > 850 && count < 1150);
    }
    CHECK_EQ(random.Below(0), 0U);
    CHECK_EQ(random.Below(1), 0U);

    const Fixed low = Fixed::FromInt(-2);
    const Fixed high = Fixed::FromInt(3);
    for (int i = 0; i < 1000; ++i) {
        const Fixed value = random.Between(low, high);
        CHECK(value >= low && value <= high);
    }
    CHECK_EQ(random.Between(high, low), high);
    for (int i = 0; i < 1000; ++i) {
        const Fixed value = random.Between(Fixed::Min(), Fixed::Max());
        CHECK(value >= Fixed::Min() && value <= Fixed::Max());
    }
}

TEST(Random, SeedsDiffer) {
    CHECK(Random(1).Next() != Random(2).Next());
    CHECK(Random(1, 1).Next() != Random(1, 2).Next());
}
