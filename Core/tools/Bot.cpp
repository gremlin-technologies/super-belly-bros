#include "Bot.h"

#include <algorithm>

using namespace sumo;

namespace bots {
namespace {

SimInput Toward(Vec2 way, bool belly) {
    const Vec2 stick = Normalized(way) * Fixed::FromInt(127);
    SimInput input;
    input.move_x = static_cast<std::int8_t>(stick.x.Raw() / Fixed::kOneRaw);
    input.move_y = static_cast<std::int8_t>(stick.y.Raw() / Fixed::kOneRaw);
    input.buttons = belly ? SimInput::kBelly : std::uint8_t{0};
    return input;
}

Fixed Percent(std::int32_t value) { return Fixed::FromRatio(value, 100); }

}  // namespace

void Bot::Decide(const SimState& seen, const SimTuning& tuning) {
    const std::uint32_t roll = random_.Below(100);
    side_ = random_.Below(2) == 0 ? 1 : -1;
    const Fixed apart = Length(seen.wrestlers[0].position - seen.wrestlers[1].position);
    const Fixed close = tuning.belly_radius * Percent(330);
    // Up close there's no time for a full charge, so they go for quick ones.
    if (roll < (apart < close ? 75U : 60U)) {
        plan_ = Plan::kCharge;
        const std::uint32_t full =
            static_cast<std::uint32_t>((tuning.charge_time * Fixed::FromInt(kTicksPerSecond)).Raw() / Fixed::kOneRaw);
        wanted_charge_ = apart < close ? 2 + random_.Below(full / 2 + 1) : full / 2 + random_.Below(full + 1);
        ticks_left_ = wanted_charge_ + 60;
    } else {
        plan_ = Plan::kWait;
        ticks_left_ = 12 + random_.Below(30);
    }
}

SimInput Bot::Press(const SimState& now, const SimTuning& tuning) {
    memory_[now.tick % kMemory] = now;
    seen_count_ = std::min<std::uint32_t>(seen_count_ + 1, kMemory);
    const std::uint32_t late = std::min(skill_.reaction, seen_count_ - 1);
    const SimState& seen = memory_[(now.tick - late) % kMemory];

    // A wrestler knows where they are themselves, and sees the other one late.
    const Wrestler& me = now.wrestlers[player_];
    const Wrestler& other = seen.wrestlers[1 - player_];
    const Vec2 to_other = other.position - me.position;
    const Fixed apart = Length(to_other);
    const Vec2 ahead = Normalized(to_other);
    const Vec2 aside = Vec2{-ahead.y, ahead.x} * Fixed::FromInt(side_);
    const Fixed from_middle = Length(me.position);

    // In trouble: get back in.
    if (seen.wrestlers[player_].teeter > 0 || from_middle > tuning.ring_radius * Percent(90)) {
        plan_ = Plan::kWait;
        ticks_left_ = 0;
        return Toward(-me.position, false);
    }

    // A launch that's coming this way: dodge it, or let go at the last moment.
    const Vec2 their_way = other.velocity;
    const bool coming = other.launch > 0 && Dot(Normalized(their_way), -ahead) > Percent(80);
    if (!coming) {
        answered_ = false;
    } else if (!answered_) {
        answered_ = true;
        if (random_.Below(100) < skill_.alert) {
            // Contact is this many ticks away, counting from what it sees.
            const Fixed gap = Max(apart - tuning.belly_radius * Fixed::FromInt(2), Fixed());
            const Fixed ticks = gap / Max(Length(their_way), Fixed::FromInt(1)) * Fixed::FromInt(kTicksPerSecond);
            const std::int32_t contact = ticks.Raw() / Fixed::kOneRaw - static_cast<std::int32_t>(late);
            const std::int32_t slip = static_cast<std::int32_t>(random_.Below(2 * skill_.timing_error + 1)) -
                                      static_cast<std::int32_t>(skill_.timing_error);
            if (contact > 1) {
                plan_ = me.charge > 0 || random_.Below(2) == 0 ? Plan::kBump : Plan::kDodge;
                ticks_left_ = static_cast<std::uint32_t>(std::max(contact - 2 + (plan_ == Plan::kBump ? slip : 8), 1));
            }
        }
    }

    if (ticks_left_ == 0) {
        Decide(seen, tuning);
    }
    --ticks_left_;

    // Drift back to the middle a little, whatever the plan.
    const Vec2 home = -(me.position / tuning.ring_radius);
    switch (plan_) {
    case Plan::kBump:
        return Toward(ahead, ticks_left_ > 0);
    case Plan::kDodge:
        return Toward(aside + home, false);
    case Plan::kCharge: {
        const Fixed reach = tuning.belly_radius * Fixed::FromInt(2) + tuning.launch_full * tuning.launch_time;
        const bool ready = me.charge >= wanted_charge_ && apart < reach;
        if (ready || ticks_left_ == 0) {
            ticks_left_ = 0;
            return Toward(ahead, false);
        }
        return Toward(ahead + home * Percent(50), true);
    }
    case Plan::kWait:
        break;
    }
    const Fixed keep = tuning.belly_radius * Fixed::FromInt(5);
    return Toward(ahead * Clamp(apart - keep, Fixed::FromInt(-1), Fixed::FromInt(1)) + aside + home, false);
}

}  // namespace bots
