// Carries packets between two copies of the game. Packets may get lost, arrive twice,
// late or in another order. Whoever reads them must expect any bytes at all.
#pragma once

#include <cstddef>
#include <cstdint>

namespace sumo {

enum class LinkState : std::uint8_t {
    kWaiting,    // Nobody has been heard from yet.
    kConnected,  // A packet from the other side has arrived.
    kFailed,     // This link can't work, for example because its port is taken.
};

class Transport {
public:
    Transport() = default;
    Transport(const Transport&) = delete;
    Transport& operator=(const Transport&) = delete;
    virtual ~Transport() = default;

    // Sends one packet, or drops it when there's nobody to send it to yet.
    virtual void Send(const std::uint8_t* bytes, std::size_t size) = 0;

    // Copies the next waiting packet into buffer and returns its size, or returns 0 when
    // none is left. A packet larger than the buffer is dropped.
    virtual std::size_t Receive(std::uint8_t* buffer, std::size_t capacity) = 0;

    virtual LinkState State() const = 0;
};

}  // namespace sumo
