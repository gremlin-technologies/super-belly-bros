#include "sumo/LockstepMatch.h"

namespace sumo {

// The first kInputDelay ticks run with nothing pressed, on both sides.
LockstepMatch::LockstepMatch(Transport& transport, std::size_t local_player, const SimTuning& tuning)
    : transport_(transport), local_player_(local_player == 0 ? 0 : 1), tuning_(tuning) {
    hashes_[0] = HashState(current_);
}

Vec2 LockstepMatch::ShownPosition(std::size_t player) const {
    return Blend(previous_.wrestlers[player].position, current_.wrestlers[player].position,
                 clock_.Progress());
}

bool LockstepMatch::FindHash(std::uint32_t tick, std::uint64_t& hash) const {
    if (tick > current_.tick || current_.tick - tick >= kKept) {
        return false;
    }
    hash = hashes_[tick % kKept];
    return true;
}

bool LockstepMatch::CanStep() const {
    return status_ == Status::kPlaying && current_.tick < next_press_ &&
           current_.tick < next_remote_press_;
}

void LockstepMatch::AddPress(const SimInput& input) {
    local_presses_[next_press_ % kKept] = input;
    ++next_press_;
}

void LockstepMatch::StepOnce() {
    SimInputs inputs;
    inputs[local_player_] = local_presses_[current_.tick % kKept];
    inputs[1 - local_player_] = remote_presses_[current_.tick % kKept];
    previous_ = current_;
    current_ = Step(current_, inputs, tuning_);
    if (previous_.reset > 0 && current_.reset == 0) {
        // A new round. They stand on their marks at once, and don't fly there.
        previous_ = current_;
    }
    hashes_[current_.tick % kKept] = HashState(current_);
    CheckHash();
}

void LockstepMatch::ReceiveAll() {
    if (transport_.State() == LinkState::kFailed) {
        status_ = Status::kLinkFailed;
        return;
    }
    // One byte more than a packet may have, so a longer one shows up as too long.
    std::array<std::uint8_t, InputPacket::kLargestSize + 1> bytes{};
    // A flood of packets can't freeze the game.
    for (int i = 0; i < 256; ++i) {
        const std::size_t size = transport_.Receive(bytes.data(), bytes.size());
        if (size == 0) {
            return;
        }
        InputPacket packet;
        if (ReadPacket(bytes.data(), size, packet) && packet.player != local_player_) {
            Take(packet);
        }
    }
}

void LockstepMatch::Take(const InputPacket& packet) {
    // They can't need a tick we haven't pressed anything for, or have played a tick they
    // don't have our presses for. Believing the second would hide every later hash.
    if (packet.needs_tick > next_press_ || packet.hash_tick > packet.needs_tick) {
        return;
    }
    if (status_ == Status::kWaiting) {
        status_ = Status::kPlaying;
    }
    if (packet.needs_tick > confirmed_) {
        confirmed_ = packet.needs_tick;
    }
    for (std::uint32_t i = 0; i < packet.input_count; ++i) {
        const std::uint64_t tick = std::uint64_t{packet.first_tick} + i;
        const bool is_next = tick == next_remote_press_;
        const bool fits = tick < std::uint64_t{current_.tick} + kKept;
        if (is_next && fits) {
            remote_presses_[next_remote_press_ % kKept] = packet.inputs[i];
            ++next_remote_press_;
        }
    }
    if (packet.hash_tick >= remote_hash_tick_) {
        has_remote_hash_ = true;
        remote_hash_tick_ = packet.hash_tick;
        remote_hash_ = packet.hash;
        CheckHash();
    }
}

void LockstepMatch::CheckHash() {
    if (!has_remote_hash_ || remote_hash_tick_ > current_.tick) {
        return;
    }
    has_remote_hash_ = false;
    std::uint64_t ours = 0;
    if (FindHash(remote_hash_tick_, ours) && ours != remote_hash_) {
        status_ = Status::kOutOfStep;
    }
}

void LockstepMatch::SendWhenDue(std::int64_t nanoseconds) {
    send_clock_.Add(nanoseconds);
    if (!send_clock_.HasTick()) {
        return;
    }
    while (send_clock_.HasTick()) {
        send_clock_.TakeTick();
    }
    InputPacket packet;
    packet.player = static_cast<std::uint8_t>(local_player_);
    packet.needs_tick = next_remote_press_;
    packet.hash_tick = current_.tick;
    packet.hash = hashes_[current_.tick % kKept];
    packet.first_tick = confirmed_ < kInputDelay ? kInputDelay : confirmed_;
    while (packet.input_count < InputPacket::kMostInputs &&
           packet.first_tick + packet.input_count < next_press_) {
        packet.inputs[packet.input_count] =
            local_presses_[(packet.first_tick + packet.input_count) % kKept];
        ++packet.input_count;
    }
    InputPacket::Buffer bytes{};
    const std::size_t size = WritePacket(packet, bytes);
    transport_.Send(bytes.data(), size);
}

}  // namespace sumo
