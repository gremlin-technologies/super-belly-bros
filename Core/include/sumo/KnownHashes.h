// Hashes every build must reproduce, plain or inside Unreal. Update them in the same
// change that alters the start state or what idle players do.
#pragma once

#include <cstdint>

namespace sumo {

constexpr std::uint64_t kStartHash = 13228467669847811648ULL;
constexpr std::uint64_t kHundredIdleTicksHash = 9724293977666232028ULL;

}  // namespace sumo
