// A small seeded random generator (PCG32). The same seed gives the same numbers
// everywhere, which the standard library's distributions don't promise.
#pragma once

#include <cstdint>

#include "sumo/Fixed.h"

namespace sumo {

class Random {
public:
    explicit constexpr Random(std::uint64_t seed, std::uint64_t stream = 0)
        : step_((stream << 1) | 1) {
        Next();
        state_ += seed;
        Next();
    }

    constexpr std::uint32_t Next() {
        const std::uint64_t old = state_;
        state_ = old * 6364136223846793005ULL + step_;
        const auto mixed = static_cast<std::uint32_t>((((old >> 18) ^ old) >> 27) & 0xFFFFFFFFU);
        const auto turn = static_cast<std::uint32_t>(old >> 59);
        return (mixed >> turn) | (mixed << ((32U - turn) & 31U));
    }

    // 0 to limit - 1, every value equally likely. A limit of 0 gives 0.
    constexpr std::uint32_t Below(std::uint32_t limit) {
        if (limit == 0) {
            return 0;
        }
        const std::uint32_t uneven = (0U - limit) % limit;
        std::uint32_t value = Next();
        while (value < uneven) {
            value = Next();
        }
        return value % limit;
    }

    // low to high, both included. Returns low when high isn't above it.
    constexpr Fixed Between(Fixed low, Fixed high) {
        if (high <= low) {
            return low;
        }
        const std::int64_t span = static_cast<std::int64_t>(high.Raw()) - low.Raw();
        const std::uint32_t offset =
            span >= UINT32_MAX ? Next() : Below(static_cast<std::uint32_t>(span) + 1U);
        return Fixed::FromRaw(static_cast<std::int64_t>(low.Raw()) + offset);
    }

private:
    std::uint64_t state_ = 0;
    std::uint64_t step_ = 1;
};

}  // namespace sumo
