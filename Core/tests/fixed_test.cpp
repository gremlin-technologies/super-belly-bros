#include "Test.h"
#include "sumo/Random.h"

using sumo::Fixed;

namespace {
constexpr Fixed Raw(std::int64_t raw) { return Fixed::FromRaw(raw); }
constexpr Fixed Int(std::int32_t value) { return Fixed::FromInt(value); }
constexpr Fixed Half() { return Raw(32768); }
}  // namespace

TEST(Fixed, ConvertsWholeNumbersAndRatios) {
    CHECK_EQ(Int(3).Raw(), 3 * 65536);
    CHECK_EQ(Int(-3).Raw(), -3 * 65536);
    CHECK_EQ(Fixed::FromRatio(1, 2), Half());
    CHECK_EQ(Fixed::FromRatio(42, 10).Raw(), 275251);  // 275251.2
    CHECK_EQ(Fixed::FromRatio(1, 3).Raw(), 21845);     // 21845.33
    CHECK_EQ(Fixed::FromRatio(2, 3).Raw(), 43691);     // 43690.67
    CHECK_EQ(Fixed::FromRatio(-2, 3).Raw(), -43691);
    CHECK_EQ(Fixed::FromRatio(2, -3).Raw(), -43691);
}

TEST(Fixed, AddsAndSubtracts) {
    CHECK_EQ(Int(2) + Half(), Raw(163840));
    CHECK_EQ(Int(2) - Int(5), Int(-3));
    CHECK_EQ(-Int(7), Int(-7));
}

TEST(Fixed, MultipliesAndRoundsToNearest) {
    CHECK_EQ(Int(6) * Int(7), Int(42));
    CHECK_EQ(Int(-6) * Int(7), Int(-42));
    CHECK_EQ(Raw(1) * Half(), Raw(1));    // exactly half a step rounds away from zero
    CHECK_EQ(Raw(-1) * Half(), Raw(-1));
    CHECK_EQ(Raw(1) * Raw(32767), Raw(0));  // just under half a step
    CHECK_EQ(Raw(3) * Half(), Raw(2));      // 1.5
    CHECK_EQ(Raw(-3) * Half(), Raw(-2));
}

TEST(Fixed, DividesAndRoundsToNearest) {
    CHECK_EQ(Int(42) / Int(6), Int(7));
    CHECK_EQ(Int(1) / Int(3), Raw(21845));
    CHECK_EQ(Int(2) / Int(3), Raw(43691));
    CHECK_EQ(Int(-2) / Int(3), Raw(-43691));
    CHECK_EQ(Int(2) / Int(-3), Raw(-43691));
    CHECK_EQ(Raw(1) / Int(2), Raw(1));
    CHECK_EQ(Raw(-1) / Int(2), Raw(-1));
}

TEST(Fixed, DividingByZeroIsDefined) {
    CHECK_EQ(Int(5) / Int(0), Fixed::Max());
    CHECK_EQ(Int(-5) / Int(0), Fixed::Min());
    CHECK_EQ(Int(0) / Int(0), Int(0));
    CHECK_EQ(Fixed::FromRatio(1, 0), Fixed::Max());
}

TEST(Fixed, StopsAtTheLimits) {
    CHECK_EQ(Fixed::Max() + Raw(1), Fixed::Max());
    CHECK_EQ(Fixed::Min() - Raw(1), Fixed::Min());
    CHECK_EQ(Fixed::Max() * Fixed::Max(), Fixed::Max());
    CHECK_EQ(Fixed::Max() * Fixed::Min(), Fixed::Min());
    CHECK_EQ(Fixed::Min() * Fixed::Min(), Fixed::Max());
    CHECK_EQ(Fixed::Max() / Raw(1), Fixed::Max());
    CHECK_EQ(Fixed::Max() / Raw(-1), Fixed::Min());
    CHECK_EQ(Raw(INT64_MAX), Fixed::Max());
    CHECK_EQ(Raw(INT64_MIN), Fixed::Min());
    CHECK_EQ(Raw(INT32_MIN), Fixed::Min());
    CHECK_EQ(-Fixed::Min(), Fixed::Max());
    CHECK_EQ(Int(40000), Fixed::Max());
}

// The biggest numbers a match should reach: 100 m/s closing speed and 100 m of
// distance, far past the 9.5 m/s launch and the ring of about 4.5 m.
TEST(Fixed, HoldsTheLargestMatchValues) {
    CHECK_EQ(Int(100) * Int(100), Int(10000));
    CHECK_EQ(Int(100) * Int(100) + Int(100) * Int(100), Int(20000));
    CHECK(Int(100) * Int(100) * Int(3) < Fixed::Max());
    CHECK_EQ(Int(100) / Fixed::FromRatio(1, 60), Raw(393312023));  // 1/60 is 1092 steps
    CHECK_EQ(sumo::Sqrt(Int(20000)).Raw(), 9268190);                // 141.4214
}

TEST(Fixed, TakesSquareRoots) {
    CHECK_EQ(sumo::Sqrt(Int(0)), Int(0));
    CHECK_EQ(sumo::Sqrt(Int(-4)), Int(0));
    CHECK_EQ(sumo::Sqrt(Int(4)), Int(2));
    CHECK_EQ(sumo::Sqrt(Int(2)).Raw(), 92682);        // 92681.9
    CHECK_EQ(sumo::Sqrt(Raw(1)).Raw(), 256);
    CHECK_EQ(sumo::Sqrt(Fixed::Max()).Raw(), 11863283);  // 181.0193
    CHECK_EQ(sumo::SquareRoot(0), std::uint64_t{0});
    CHECK_EQ(sumo::SquareRoot(6), std::uint64_t{2});   // 2.449
    CHECK_EQ(sumo::SquareRoot(7), std::uint64_t{3});   // 2.646
    CHECK_EQ(sumo::SquareRoot(UINT64_MAX), std::uint64_t{4294967296});
}

TEST(Fixed, SquareRootIsTheNearestOne) {
    sumo::Random random(11);
    for (int i = 0; i < 20000; ++i) {
        const std::uint64_t high = random.Next();
        const std::uint64_t low = random.Next();
        const std::uint32_t shift = random.Below(63);
        const std::uint64_t value = ((high << 32) | low) >> shift;
        const std::uint64_t root = sumo::SquareRoot(value);
        // (root - 1/2)^2 < value <= (root + 1/2)^2, in whole numbers.
        const bool high_enough = root >= 4294967296ULL || value <= root * root + root;
        const bool low_enough = root == 0 || value > root * (root - 1);
        CHECK(high_enough && low_enough);
    }
}

TEST(Fixed, ClampsAndCompares) {
    CHECK_EQ(sumo::Clamp(Int(5), Int(0), Int(3)), Int(3));
    CHECK_EQ(sumo::Clamp(Int(-5), Int(0), Int(3)), Int(0));
    CHECK_EQ(sumo::Clamp(Int(2), Int(0), Int(3)), Int(2));
    CHECK_EQ(sumo::Abs(Int(-2)), Int(2));
    CHECK(Int(1) < Int(2) && Int(-2) < Int(-1) && Int(2) >= Int(2) && Int(2) != Int(3));
}

TEST(Fixed, MirrorsExactly) {
    sumo::Random random(7);
    for (int i = 0; i < 20000; ++i) {
        const Fixed a = Raw(static_cast<std::int32_t>(random.Next() >> 1) - (1 << 30));
        const Fixed b = Raw(static_cast<std::int32_t>(random.Next() >> 1) - (1 << 30));
        CHECK_EQ(-a * b, -(a * b));
        CHECK_EQ(-a / b, -(a / b));
        CHECK_EQ(-a + -b, -(a + b));
    }
}

TEST(Fixed, WorksAtCompileTime) {
    static_assert(Fixed::FromInt(6) * Fixed::FromInt(7) == Fixed::FromInt(42));
    static_assert(sumo::Sqrt(Fixed::FromInt(9)) == Fixed::FromInt(3));
    static_assert(sizeof(Fixed) == 4);
}
