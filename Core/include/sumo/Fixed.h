// Whole-number math for the simulation.
//
// Fixed is a signed number with 16 bits before the point and 16 after (Q16.16).
// It covers about -32768 to 32768 in steps of 1/65536. In meters, that is a step of
// 15 micrometers.
//
// Every operation is defined for every input and gives the same bits on every
// compiler:
//   - Results that don't fit stop at the largest or smallest value (they saturate).
//   - Multiply and divide round to nearest, and halves round away from zero. That
//     makes -a * b the exact mirror of a * b, so neither player has an edge.
//   - Dividing by zero gives the largest value with the sign of the top, and 0 / 0
//     gives 0.
#pragma once

#include <cstdint>

namespace sumo {

class Fixed {
public:
    static constexpr std::int32_t kOneRaw = 65536;
    // The range is symmetric: INT32_MIN is never stored, so negation can't overflow.
    static constexpr std::int32_t kMaxRaw = INT32_MAX;

    constexpr Fixed() = default;

    static constexpr Fixed FromRaw(std::int64_t raw) { return Fixed(Saturate(raw)); }
    static constexpr Fixed FromInt(std::int32_t value) {
        return FromRaw(static_cast<std::int64_t>(value) * kOneRaw);
    }
    // top / bottom, rounded to nearest. FromRatio(42, 10) is 4.2.
    static constexpr Fixed FromRatio(std::int32_t top, std::int32_t bottom) {
        return FromRaw(DivideRounded(static_cast<std::int64_t>(top) * kOneRaw, bottom));
    }
    // Rounds a product of two raw values, or a sum of such products, back to a Fixed.
    static constexpr Fixed FromRawProduct(std::int64_t product) {
        return FromRaw(DivideRounded(product, kOneRaw));
    }
    static constexpr Fixed Max() { return Fixed(kMaxRaw); }
    static constexpr Fixed Min() { return Fixed(-kMaxRaw); }

    constexpr std::int32_t Raw() const { return raw_; }

    constexpr Fixed operator-() const { return Fixed(-raw_); }
    constexpr Fixed operator+(Fixed o) const { return FromRaw(Wide() + o.Wide()); }
    constexpr Fixed operator-(Fixed o) const { return FromRaw(Wide() - o.Wide()); }
    constexpr Fixed operator*(Fixed o) const {
        return FromRawProduct(Wide() * o.Wide());
    }
    constexpr Fixed operator/(Fixed o) const {
        return FromRaw(DivideRounded(Wide() * kOneRaw, o.raw_));
    }
    constexpr Fixed& operator+=(Fixed o) { return *this = *this + o; }
    constexpr Fixed& operator-=(Fixed o) { return *this = *this - o; }
    constexpr Fixed& operator*=(Fixed o) { return *this = *this * o; }
    constexpr Fixed& operator/=(Fixed o) { return *this = *this / o; }

    constexpr bool operator==(Fixed o) const { return raw_ == o.raw_; }
    constexpr bool operator!=(Fixed o) const { return raw_ != o.raw_; }
    constexpr bool operator<(Fixed o) const { return raw_ < o.raw_; }
    constexpr bool operator<=(Fixed o) const { return raw_ <= o.raw_; }
    constexpr bool operator>(Fixed o) const { return raw_ > o.raw_; }
    constexpr bool operator>=(Fixed o) const { return raw_ >= o.raw_; }

private:
    explicit constexpr Fixed(std::int32_t raw) : raw_(raw) {}

    // Rounds to nearest, halves away from zero. bottom == 0 follows the rule above.
    // bottom always fits in 32 bits here, so its size can't overflow.
    static constexpr std::int64_t DivideRounded(std::int64_t top, std::int64_t bottom) {
        if (bottom == 0) {
            return top == 0 ? 0 : (top > 0 ? INT64_MAX : -INT64_MAX);
        }
        const std::int64_t whole = top / bottom;
        const std::int64_t rest = top % bottom;
        const std::int64_t rest_size = rest < 0 ? -rest : rest;
        const std::int64_t bottom_size = bottom < 0 ? -bottom : bottom;
        if (rest_size < bottom_size - rest_size) {
            return whole;
        }
        return (top < 0) == (bottom < 0) ? whole + 1 : whole - 1;
    }

    static constexpr std::int32_t Saturate(std::int64_t raw) {
        return static_cast<std::int32_t>(raw > kMaxRaw ? kMaxRaw : (raw < -kMaxRaw ? -kMaxRaw : raw));
    }
    constexpr std::int64_t Wide() const { return raw_; }

    std::int32_t raw_ = 0;
};

constexpr Fixed Abs(Fixed v) { return v.Raw() < 0 ? -v : v; }
constexpr Fixed Min(Fixed a, Fixed b) { return b < a ? b : a; }
constexpr Fixed Max(Fixed a, Fixed b) { return a < b ? b : a; }
constexpr Fixed Clamp(Fixed v, Fixed low, Fixed high) { return Min(Max(v, low), high); }

// Square root of a 64-bit whole number, rounded to nearest.
constexpr std::uint64_t SquareRoot(std::uint64_t value) {
    std::uint64_t rest = value;
    std::uint64_t root = 0;
    std::uint64_t bit = std::uint64_t{1} << 62;
    while (bit > value) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (rest >= root + bit) {
            rest -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return rest > root ? root + 1 : root;
}

// Negative inputs give 0.
constexpr Fixed Sqrt(Fixed v) {
    if (v.Raw() <= 0) {
        return Fixed();
    }
    const auto wide = static_cast<std::uint64_t>(v.Raw()) * static_cast<std::uint64_t>(Fixed::kOneRaw);
    return Fixed::FromRaw(static_cast<std::int64_t>(SquareRoot(wide)));
}

}  // namespace sumo
