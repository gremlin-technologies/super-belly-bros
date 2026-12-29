// Players for the feel report. They see the match a moment late, like people do, and make
// their mind up again and again. Whole-number math only, so a seed gives the same rounds on
// every compiler.
#pragma once

#include <array>
#include <cstdint>

#include "sumo/Random.h"
#include "sumo/Sim.h"

namespace bots {

struct Skill {
    // Ticks between something happening and the bot knowing.
    std::uint32_t reaction;
    // How many ticks early or late it lets go for a perfect bump.
    std::uint32_t timing_error;
    // Out of 100, how often it answers a launch at all.
    std::uint32_t alert;
    // Out of 100, how often it blocks or steps on a guess when someone near could launch. Whoever
    // plays better guesses less.
    std::uint32_t guard = 15;
    // Out of 100, how often it has a feeling for when a launch comes. People get that from the
    // rhythm of the other one, because most launches are too fast to see and answer.
    std::uint32_t reads = 35;
    // Out of 100, how often it attacks someone who isn't open.
    std::uint32_t attack = 100;
};

// Levels 1 to 3, worst first.
constexpr Skill kSkills[] = {
    {20, 8, 30, 20, 10},
    {15, 5, 60},
    {11, 3, 85, 10, 50},
};

class Bot {
public:
    Bot(const Skill& skill, std::size_t player, std::uint64_t seed)
        : skill_(skill), player_(player), random_(seed, player), target_(player == 0 ? 1 : 0) {}

    sumo::SimInput Press(const sumo::SimState& now, const sumo::SimTuning& tuning);

private:
    enum class Plan { kWait, kCharge, kDodge, kBump, kGuard };

    // The one it goes for: whoever still stands and is nearest, but sometimes someone else.
    void PickTarget(const sumo::SimState& seen);
    void Decide(const sumo::SimState& seen, const sumo::SimTuning& tuning);

    static constexpr std::size_t kMemory = 32;

    Skill skill_;
    std::size_t player_;
    sumo::Random random_;
    std::array<sumo::SimState, kMemory> memory_{};
    std::uint32_t seen_count_ = 0;
    std::size_t target_ = 0;

    Plan plan_ = Plan::kWait;
    std::uint32_t ticks_left_ = 0;
    std::uint32_t wanted_charge_ = 0;
    std::int32_t side_ = 1;
    // Whether it has already made its mind up about the launch it sees.
    bool answered_ = false;
    // The same for the charge it sees.
    bool guessed_ = false;
    // Whether the next tap is a step or a block.
    bool steps_ = false;
};

}  // namespace bots
