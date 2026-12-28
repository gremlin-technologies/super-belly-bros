// Two transports joined in memory, which can lose, delay, repeat and reorder packets.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "sumo/Random.h"
#include "sumo/Transport.h"

namespace test {

struct LinkTrouble {
    std::uint32_t lost_percent = 0;
    std::uint32_t repeated_percent = 0;
    // Each packet takes from 0 to this many turns to arrive, so they can pass each other.
    std::uint32_t most_delay = 0;
};

class MemoryLink {
public:
    MemoryLink(std::uint64_t seed, LinkTrouble trouble)
        : random_(seed), trouble_(trouble), ends_{End(*this, 0), End(*this, 1)} {}
    MemoryLink(const MemoryLink&) = delete;
    MemoryLink& operator=(const MemoryLink&) = delete;

    sumo::Transport& Side(std::size_t side) { return ends_[side]; }
    void NextTurn() { ++turn_; }
    void Cut(bool cut) { cut_ = cut; }
    // Puts bytes in a side's inbox as if the other side, or a stranger, had sent them.
    void Inject(std::size_t to, std::vector<std::uint8_t> bytes) {
        ends_[to].inbox.push_back({turn_, std::move(bytes)});
    }
    std::size_t sent = 0;

private:
    struct Packet {
        std::uint64_t arrives;
        std::vector<std::uint8_t> bytes;
    };

    class End : public sumo::Transport {
    public:
        End(MemoryLink& link, std::size_t side) : link_(link), side_(side) {}

        void Send(const std::uint8_t* bytes, std::size_t size) override {
            link_.Deliver(1 - side_, {bytes, bytes + size});
        }
        std::size_t Receive(std::uint8_t* buffer, std::size_t capacity) override {
            for (;;) {
                const auto next = std::find_if(inbox.begin(), inbox.end(), [this](const Packet& p) {
                    return p.arrives <= link_.turn_;
                });
                if (next == inbox.end()) {
                    return 0;
                }
                const std::vector<std::uint8_t> bytes = std::move(next->bytes);
                inbox.erase(next);
                if (!bytes.empty() && bytes.size() <= capacity) {
                    std::copy(bytes.begin(), bytes.end(), buffer);
                    return bytes.size();
                }
            }
        }
        sumo::LinkState State() const override { return sumo::LinkState::kConnected; }

        std::vector<Packet> inbox;

    private:
        MemoryLink& link_;
        std::size_t side_;
    };

    void Deliver(std::size_t to, const std::vector<std::uint8_t>& bytes) {
        ++sent;
        const std::uint32_t copies = random_.Below(100) < trouble_.repeated_percent ? 2 : 1;
        for (std::uint32_t i = 0; i < copies; ++i) {
            const bool lost = random_.Below(100) < trouble_.lost_percent;
            const std::uint32_t delay = random_.Below(trouble_.most_delay + 1);
            if (!lost && !cut_) {
                ends_[to].inbox.push_back({turn_ + delay, bytes});
            }
        }
    }

    sumo::Random random_;
    LinkTrouble trouble_;
    std::uint64_t turn_ = 0;
    bool cut_ = false;
    End ends_[2];
};

}  // namespace test
