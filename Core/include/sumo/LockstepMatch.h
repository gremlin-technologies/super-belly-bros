// Runs a match shared by two copies of the game, each with one player.
//
// Both copies run the same ticks with the same presses. A tick waits until both players'
// presses for it are here, so one slow link slows both copies down. SUMO-19 replaces the
// waiting with rollback.
#pragma once

#include <array>
#include <cstdint>

#include "sumo/InputPacket.h"
#include "sumo/Sim.h"
#include "sumo/TickClock.h"
#include "sumo/Transport.h"

namespace sumo {

class SUMO_API LockstepMatch {
public:
    enum class Status : std::uint8_t {
        kWaiting,    // The other player hasn't shown up yet.
        kPlaying,
        kOutOfStep,  // The two copies disagree. The match has stopped.
        kLinkFailed,
    };

    // Presses count this many ticks after they're made, which leaves time to deliver them.
    static constexpr std::uint32_t kInputDelay = 3;

    // Both copies need the same tuning and different players. The transport must outlive
    // the match.
    LockstepMatch(Transport& transport, std::size_t local_player, const SimTuning& tuning = {});

    // Moves on by one frame. press(tick) gives this player's input for a coming tick, and
    // is called once for each tick in order. Returns how many ticks ran.
    template <typename InputSource>
    int Advance(std::int64_t nanoseconds, InputSource&& press) {
        ReceiveAll();
        clock_.Add(nanoseconds);
        int ticks = 0;
        while (clock_.HasTick()) {
            if (WantsPress()) {
                AddPress(press(next_press_));
            }
            if (!CanStep()) {
                break;
            }
            clock_.TakeTick();
            StepOnce();
            ++ticks;
        }
        SendWhenDue(nanoseconds);
        return ticks;
    }

    Status GetStatus() const { return status_; }
    std::size_t LocalPlayer() const { return local_player_; }
    const SimState& Current() const { return current_; }

    // The hash of the state at the start of a tick. Only the newest kKept ticks are known.
    bool FindHash(std::uint32_t tick, std::uint64_t& hash) const;

    // Where to draw a wrestler now, between the last two ticks.
    Vec2 ShownPosition(std::size_t player) const;

    // More than twice the ticks that can be on their way at once.
    static constexpr std::uint32_t kKept = 128;

private:
    static_assert(InputPacket::kMostInputs < kKept);

    // One new press for each tick, always kInputDelay ahead of the match.
    bool WantsPress() const {
        return status_ == Status::kPlaying && next_press_ <= current_.tick + kInputDelay;
    }
    bool CanStep() const;
    void AddPress(const SimInput& input);
    void StepOnce();
    void ReceiveAll();
    void Take(const InputPacket& packet);
    void CheckHash();
    void SendWhenDue(std::int64_t nanoseconds);

    Transport& transport_;
    std::size_t local_player_;
    SimTuning tuning_;
    Status status_ = Status::kWaiting;

    TickClock clock_;
    TickClock send_clock_;
    SimState previous_ = StartState();
    SimState current_ = StartState();

    // All of these hold tick t at t % kKept. Presses are known for every tick before
    // next_press_ and next_remote_press_.
    std::array<SimInput, kKept> local_presses_{};
    std::array<SimInput, kKept> remote_presses_{};
    std::array<std::uint64_t, kKept> hashes_{};
    std::uint32_t next_press_ = kInputDelay;
    std::uint32_t next_remote_press_ = kInputDelay;
    // The other side has our presses before this tick.
    std::uint32_t confirmed_ = 0;

    // The newest hash from the other side that hasn't been compared yet.
    bool has_remote_hash_ = false;
    std::uint32_t remote_hash_tick_ = 0;
    std::uint64_t remote_hash_ = 0;
};

}  // namespace sumo
