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

void Bot::PickTarget(const SimState& seen) {
    if (seen.players == 2) {
        return;
    }
    const auto stands = [&](std::size_t i) { return i != player_ && seen.wrestlers[i].out == 0; };
    std::uint32_t others = 0;
    for (std::size_t i = 0; i < seen.players; ++i) {
        others += stands(i) ? 1U : 0U;
    }
    if (others == 0) {
        return;
    }
    if (random_.Below(4) == 0) {
        std::uint32_t skip = random_.Below(others);
        for (std::size_t i = 0; i < seen.players; ++i) {
            if (stands(i) && skip-- == 0) {
                target_ = i;
                return;
            }
        }
    }
    // People can't see a difference of less than about 10 cm.
    const auto far = [&](std::size_t i) {
        const Vec2 between = seen.wrestlers[i].position - seen.wrestlers[player_].position;
        return (Length(between) * Fixed::FromInt(8)).Raw() / Fixed::kOneRaw;
    };
    // Two who are just as far get an even chance, or the lower number would be picked on.
    std::uint32_t ties = 0;
    target_ = player_;
    for (std::size_t i = 0; i < seen.players; ++i) {
        if (!stands(i)) {
            continue;
        }
        if (target_ == player_ || far(i) < far(target_)) {
            target_ = i;
            ties = 1;
        } else if (far(i) == far(target_) && random_.Below(++ties) == 0) {
            target_ = i;
        }
    }
}

void Bot::Decide(const SimState& seen, const SimTuning& tuning) {
    PickTarget(seen);
    const std::uint32_t roll = random_.Below(100);
    side_ = random_.Below(2) == 0 ? 1 : -1;
    const Fixed apart = Length(seen.wrestlers[player_].position - seen.wrestlers[target_].position);
    const Fixed close = tuning.belly_radius * Percent(130) + BellyReach(seen.wrestlers[player_], tuning) +
                        BellyReach(seen.wrestlers[target_], tuning);
    // Up close there's no time for a full charge, so they go for quick ones.
    // With a mega belly every launch counts, so they only attack.
    const bool mega = seen.wrestlers[player_].mega > 0;
    const bool open = seen.wrestlers[target_].recover > 0;
    if (!open && !mega && apart < close && random_.Below(100) < skill_.guard) {
        // This close a quick launch is likely, and it comes too fast to see.
        plan_ = Plan::kGuard;
        steps_ = random_.Below(2) == 0;
        ticks_left_ = 1 + random_.Below(12);
        return;
    }
    const bool attacks = open || skill_.attack >= 100 || random_.Below(100) < skill_.attack;
    if (attacks && (mega || roll < (apart < close ? 75U : 60U))) {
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
    if (seen.wrestlers[target_].out != 0) {
        PickTarget(seen);
    }
    // A launch that comes this way matters more than whoever it was after.
    for (std::size_t i = 0; i < seen.players; ++i) {
        const Wrestler& danger = seen.wrestlers[i];
        const Vec2 to_me = Normalized(me.position - danger.position);
        if (i != player_ && i != target_ && danger.out == 0 && seen.wrestlers[target_].launch == 0 &&
            danger.launch > 0 && Dot(Normalized(danger.velocity), to_me) > Percent(80)) {
            target_ = i;
        }
    }
    const Wrestler& other = seen.wrestlers[target_];
    const Vec2 to_other = other.position - me.position;
    const Fixed apart = Length(to_other);
    // How far apart they are when the bellies meet.
    const Fixed touch = BellyReach(me, tuning) + BellyReach(other, tuning);
    const Vec2 ahead = Normalized(to_other);
    const Vec2 aside = Vec2{-ahead.y, ahead.x} * Fixed::FromInt(side_);
    const Fixed from_middle = Length(me.position);
    // The edge that is about to drop is no place to be.
    const Ring edge = RingNow(now, tuning);
    const Fixed ring = edge.warns ? edge.next : edge.radius;

    // In trouble: get back in.
    if (seen.wrestlers[player_].teeter > 0 || from_middle > ring * Percent(90)) {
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
            const Fixed gap = Max(apart - touch, Fixed());
            const Fixed ticks = gap / Max(Length(their_way), Fixed::FromInt(1)) * Fixed::FromInt(kTicksPerSecond);
            const std::int32_t contact = ticks.Raw() / Fixed::kOneRaw - static_cast<std::int32_t>(late);
            const std::int32_t slip = static_cast<std::int32_t>(random_.Below(2 * skill_.timing_error + 1)) -
                                      static_cast<std::int32_t>(skill_.timing_error);
            if (contact > 1 && plan_ != Plan::kGuard) {
                if (random_.Below(100) < skill_.guard) {
                    plan_ = Plan::kGuard;
                    steps_ = random_.Below(2) == 0;
                    ticks_left_ = static_cast<std::uint32_t>(std::max(contact - 3 + slip, 1));
                } else {
                    plan_ = me.charge > 0 || random_.Below(2) == 0 ? Plan::kBump : Plan::kDodge;
                    ticks_left_ = static_cast<std::uint32_t>(std::max(contact - 2 + (plan_ == Plan::kBump ? slip : 8), 1));
                }
            }
        }
    }

    // Someone in reach charges. Most launches come before anyone can react, so it guesses when.
    const Fixed reach = touch + tuning.launch_full * tuning.launch_time;
    if (other.charge == 0) {
        guessed_ = false;
    } else if (!guessed_ && apart < reach && plan_ != Plan::kGuard) {
        guessed_ = true;
        if (random_.Below(100) < skill_.guard) {
            plan_ = Plan::kGuard;
            steps_ = random_.Below(2) == 0;
            ticks_left_ = 1 + random_.Below(20);
        }
    }
    const Wrestler& really = now.wrestlers[target_];
    if (skill_.guard > 0 && really.launch == 1 && random_.Below(100) < skill_.reads) {
        const Vec2 between = me.position - really.position;
        const Fixed speed = Dot(really.velocity, Normalized(between));
        const Fixed gap = Max(Length(between) - touch, Fixed());
        if (speed > Length(really.velocity) * Percent(80) && gap < speed * tuning.launch_time) {
            const std::int32_t contact = (gap / speed * Fixed::FromInt(kTicksPerSecond)).Raw() / Fixed::kOneRaw;
            const std::int32_t slip = static_cast<std::int32_t>(random_.Below(2 * skill_.timing_error + 1)) -
                                      static_cast<std::int32_t>(skill_.timing_error);
            plan_ = Plan::kGuard;
            steps_ = random_.Below(2) == 0;
            ticks_left_ = static_cast<std::uint32_t>(std::max(contact - 3 + slip, 1));
        }
    }
    // Timed it perfectly: a full launch is only a press away.
    if (me.counter > 0 && me.guard == 0 && me.charge == 0 && plan_ != Plan::kGuard) {
        plan_ = Plan::kCharge;
        wanted_charge_ = 2;
        ticks_left_ = 30;
    }
    // Someone open in reach: now, with as much charge as there is still time for.
    const std::uint32_t still_open = other.recover > late ? other.recover - late : 0;
    if (still_open > 10 && other.launch == 0 && Length(other.velocity) < Fixed::FromInt(4) && apart < reach &&
        plan_ != Plan::kGuard && plan_ != Plan::kCharge) {
        plan_ = Plan::kCharge;
        wanted_charge_ = still_open - 8;
        ticks_left_ = 40;
    }

    if (ticks_left_ == 0) {
        Decide(seen, tuning);
    }
    --ticks_left_;

    // Drift back to the middle a little, whatever the plan.
    const Vec2 home = -(me.position / ring);
    switch (plan_) {
    case Plan::kBump:
        return Toward(ahead, ticks_left_ > 0);
    case Plan::kDodge:
        return Toward(aside + home, false);
    case Plan::kGuard: {
        // Goes on with what it was doing, and taps when the time has come.
        SimInput input = Toward(aside + home, me.charge > 0 && ticks_left_ > 0);
        if (ticks_left_ == 0) {
            input = steps_ ? Toward(aside + home, false) : SimInput{};
            input.buttons = SimInput::kGuard;
            plan_ = Plan::kWait;
        }
        return input;
    }
    case Plan::kCharge: {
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
