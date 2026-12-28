#include "Test.h"
#include "sumo/Random.h"
#include "sumo/Vec2.h"

using sumo::Fixed;
using sumo::Vec2;

namespace {
constexpr Vec2 V(std::int32_t x, std::int32_t y) { return {Fixed::FromInt(x), Fixed::FromInt(y)}; }
}  // namespace

TEST(Vec2, AddsAndScales) {
    CHECK(V(1, 2) + V(3, -5) == V(4, -3));
    CHECK(V(1, 2) - V(3, -5) == V(-2, 7));
    CHECK(V(1, -2) * Fixed::FromInt(3) == V(3, -6));
    CHECK(V(9, -6) / Fixed::FromInt(3) == V(3, -2));
    CHECK(-V(1, -2) == V(-1, 2));
}

TEST(Vec2, MeasuresLength) {
    CHECK_EQ(sumo::Length(V(3, 4)), Fixed::FromInt(5));
    CHECK_EQ(sumo::Length(V(-3, -4)), Fixed::FromInt(5));
    CHECK_EQ(sumo::Length(V(0, 0)), Fixed());
    // Squaring these into a Fixed would saturate. The length is still right.
    CHECK_EQ(sumo::Length(V(3000, 4000)), Fixed::FromInt(5000));
    CHECK_EQ(sumo::Length({Fixed::Max(), Fixed::Max()}), Fixed::Max());
    CHECK_EQ(sumo::Length({Fixed::Min(), Fixed::Min()}), Fixed::Max());
}

TEST(Vec2, TakesDotProducts) {
    CHECK_EQ(sumo::Dot(V(1, 2), V(3, 4)), Fixed::FromInt(11));
    CHECK_EQ(sumo::Dot(V(1, 0), V(0, 1)), Fixed());
    CHECK_EQ(sumo::Dot({Fixed::Max(), Fixed::Max()}, {Fixed::Max(), Fixed::Max()}), Fixed::Max());
    CHECK_EQ(sumo::Dot({Fixed::Min(), Fixed::Min()}, {Fixed::Max(), Fixed::Max()}), Fixed::Min());
}

TEST(Vec2, NormalizesToLengthOne) {
    CHECK(sumo::Normalized(V(0, 0)) == V(0, 0));
    CHECK(sumo::Normalized(V(5, 0)) == V(1, 0));
    CHECK(sumo::Normalized(V(0, -5)) == V(0, -1));
    sumo::Random random(3);
    for (int i = 0; i < 20000; ++i) {
        const Vec2 v{random.Between(Fixed::FromInt(-100), Fixed::FromInt(100)),
                     random.Between(Fixed::FromInt(-100), Fixed::FromInt(100))};
        if (sumo::Length(v) < Fixed::FromRatio(1, 10)) {
            continue;
        }
        const Fixed off = sumo::Abs(sumo::Length(sumo::Normalized(v)) - Fixed::FromInt(1));
        CHECK(off.Raw() <= 12);  // within about 0.0002 even at 10 cm
    }
}
