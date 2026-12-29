// Who plays which wrestler, and on what. A device is any number the caller gives it: one
// controller, or half a keyboard.
#pragma once

#include <array>
#include <cstdint>

#include "sumo/Sim.h"

namespace sumo {

class Seats {
public:
    static constexpr std::int32_t kNobody = -1;
    static constexpr std::size_t kSeats = kMostPlayers;

    // The belly button went down on this device. It takes the seat of an unplugged device
    // first, or else the first free one, so the first to join plays the left wrestler.
    // Returns true when that seated it. Seated devices keep their seat.
    bool Join(std::int32_t device) {
        const std::size_t seated = SeatOf(device);
        if (seated < kSeats) {
            // A press proves that it's there, even if nobody said it was plugged back in.
            seats_[seated].unplugged = false;
            return false;
        }
        for (const bool replaces : {true, false}) {
            for (Seat& seat : seats_) {
                if (replaces ? seat.unplugged : seat.device == kNobody) {
                    seat = {device, false};
                    return true;
                }
            }
        }
        return false;
    }

    // Gives up the seat of a device. Everyone behind it moves up, so there are no gaps.
    void Leave(std::int32_t device) {
        for (std::size_t i = SeatOf(device); i < kSeats; ++i) {
            seats_[i] = i + 1 < kSeats ? seats_[i + 1] : Seat();
        }
    }

    void Unplug(std::int32_t device) { SetUnplugged(device, true); }
    void PlugIn(std::int32_t device) { SetUnplugged(device, false); }

    // The device a player uses, or kNobody.
    std::int32_t DeviceOf(std::size_t player) const { return seats_[player].device; }
    // The player on a device, or kSeats.
    std::size_t SeatOf(std::int32_t device) const {
        for (std::size_t i = 0; i < kSeats; ++i) {
            if (seats_[i].device == device) {
                return i;
            }
        }
        return kSeats;
    }
    bool IsUnplugged(std::size_t player) const { return seats_[player].unplugged; }
    bool AnyoneUnplugged() const {
        for (const Seat& seat : seats_) {
            if (seat.unplugged) {
                return true;
            }
        }
        return false;
    }
    // How many have joined. They hold the first seats, without gaps.
    std::uint32_t Count() const {
        std::uint32_t count = 0;
        for (const Seat& seat : seats_) {
            count += seat.device != kNobody ? 1U : 0U;
        }
        return count;
    }
    bool IsFull() const { return Count() == kSeats; }

private:
    struct Seat {
        std::int32_t device = kNobody;
        bool unplugged = false;
    };

    void SetUnplugged(std::int32_t device, bool unplugged) {
        const std::size_t player = SeatOf(device);
        if (player < kSeats) {
            seats_[player].unplugged = unplugged;
        }
    }

    std::array<Seat, kSeats> seats_;
};

}  // namespace sumo
