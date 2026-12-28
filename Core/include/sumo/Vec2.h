// A 2D vector on the ring floor, in meters or meters per second.
#pragma once

#include "sumo/Fixed.h"

namespace sumo {

struct Vec2 {
    Fixed x;
    Fixed y;

    constexpr Vec2 operator-() const { return {-x, -y}; }
    constexpr Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(Fixed s) const { return {x * s, y * s}; }
    constexpr Vec2 operator/(Fixed s) const { return {x / s, y / s}; }
    constexpr Vec2& operator+=(Vec2 o) { return *this = *this + o; }
    constexpr Vec2& operator-=(Vec2 o) { return *this = *this - o; }
    constexpr bool operator==(Vec2 o) const { return x == o.x && y == o.y; }
    constexpr bool operator!=(Vec2 o) const { return !(*this == o); }
};

// Adds the two products before rounding, so it rounds once. The sum always fits in 64
// bits because Fixed never stores INT32_MIN.
constexpr Fixed Dot(Vec2 a, Vec2 b) {
    const std::int64_t sum = static_cast<std::int64_t>(a.x.Raw()) * b.x.Raw() +
                             static_cast<std::int64_t>(a.y.Raw()) * b.y.Raw();
    return Fixed::FromRawProduct(sum);
}

// Correct for any vector: it never squares into a Fixed, which would saturate.
constexpr Fixed Length(Vec2 v) {
    const std::int64_t x = v.x.Raw();
    const std::int64_t y = v.y.Raw();
    const auto squared = static_cast<std::uint64_t>(x * x + y * y);
    return Fixed::FromRaw(static_cast<std::int64_t>(SquareRoot(squared)));
}

// The zero vector stays zero. The direction gets coarse when v is only a few steps long
// (a millimeter is 66 steps), so give two nearly touching bodies a direction of their own.
constexpr Vec2 Normalized(Vec2 v) {
    const Fixed length = Length(v);
    return length == Fixed() ? Vec2{} : v / length;
}

}  // namespace sumo
