// What two copies of the game send each other: button presses, and a hash to notice when
// they no longer agree.
//
// Every number is written lowest byte first, so byte order never matters.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "sumo/Sim.h"

namespace sumo {

struct InputPacket {
    static constexpr std::uint8_t kVersion = 1;
    // Two copies share a match, with one player each.
    static constexpr std::uint8_t kPlayers = 2;
    static constexpr std::size_t kMostInputs = 64;
    static constexpr std::size_t kHeaderSize = 26;
    static constexpr std::size_t kInputSize = 3;
    static constexpr std::size_t kLargestSize = kHeaderSize + kMostInputs * kInputSize;
    using Buffer = std::array<std::uint8_t, kLargestSize>;

    // Which wrestler the sender plays.
    std::uint8_t player = 0;
    // The sender has every one of the receiver's presses before this tick.
    std::uint32_t needs_tick = 0;
    // The hash of the sender's state at the start of this tick.
    std::uint32_t hash_tick = 0;
    std::uint64_t hash = 0;
    // The presses for first_tick and the ticks after it.
    std::uint32_t first_tick = 0;
    std::uint8_t input_count = 0;
    std::array<SimInput, kMostInputs> inputs;
};

// Returns the packet's size.
SUMO_API std::size_t WritePacket(const InputPacket& packet, InputPacket::Buffer& bytes);

// Returns false, and leaves packet alone, for anything that isn't exactly one whole packet
// of this version.
SUMO_API bool ReadPacket(const std::uint8_t* bytes, std::size_t size, InputPacket& packet);

}  // namespace sumo
