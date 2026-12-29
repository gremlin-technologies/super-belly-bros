#include "sumo/Sim.h"

#include <algorithm>

namespace sumo {
namespace {

// FNV-1a over each value's bytes, lowest byte first. Byte order and padding on the
// machine never matter.
class Hasher {
public:
    void operator()(std::uint32_t value) {
        for (int i = 0; i < 4; ++i) {
            hash_ ^= (value >> (8 * i)) & 0xFFU;
            hash_ *= 1099511628211ULL;
        }
    }
    void operator()(Fixed value) { (*this)(static_cast<std::uint32_t>(value.Raw())); }

    std::uint64_t Result() const { return hash_; }

private:
    std::uint64_t hash_ = 14695981039346656037ULL;
};

constexpr Fixed kTicksPerSecondFixed = Fixed::FromInt(kTicksPerSecond);

// The stick as a direction, at most 1 long, so diagonals aren't faster.
Vec2 StickDirection(const SimInput& input) {
    const Fixed one = Fixed::FromInt(1);
    const Vec2 stick{Max(Fixed::FromRatio(input.move_x, 127), -one),
                     Max(Fixed::FromRatio(input.move_y, 127), -one)};
    return Length(stick) > one ? Normalized(stick) : stick;
}

// The nearest whole number, or 0 for anything negative.
std::uint32_t ToCount(Fixed value) {
    const Fixed up = value + Fixed::FromRatio(1, 2);
    return up.Raw() <= 0 ? 0U : static_cast<std::uint32_t>(up.Raw() / Fixed::kOneRaw);
}

std::uint32_t ToTicks(Fixed seconds) { return ToCount(seconds * kTicksPerSecondFixed); }

// Pulls the velocity toward the wanted one, as feet on sand would.
void Walk(Wrestler& wrestler, Vec2 wanted, const SimTuning& tuning) {
    const Fixed share = Clamp(tuning.grip / kTicksPerSecondFixed, Fixed(), Fixed::FromInt(1));
    wrestler.velocity += (wanted - wrestler.velocity) * share;
}

// Takes the same speed off every tick, so twice as fast slides four times as far.
void Skid(Wrestler& wrestler, Fixed drag) {
    const Fixed speed = Length(wrestler.velocity);
    const Fixed lost = drag / kTicksPerSecondFixed;
    wrestler.velocity = speed <= lost ? Vec2{} : wrestler.velocity * ((speed - lost) / speed);
}

// For two others who are equally good targets: any rule will do, as long as it goes by where
// they are and not by their number. Otherwise the order of the players would matter.
bool ComesFirst(Vec2 a, Vec2 b) { return a.x != b.x ? a.x > b.x : a.y > b.y; }

// Where a launch goes: along the stick, bent toward the wrestler closest to that line. With no
// stick, straight at the nearest one.
Vec2 LaunchDirection(const SimState& state, std::size_t player, Vec2 stick, const SimTuning& tuning) {
    const bool aims = Length(stick) >= Fixed::FromRatio(1, 4);
    const Vec2 aim = Normalized(stick);
    // Whoever is out doesn't count, unless there is nobody else.
    bool anyone = false;
    for (std::size_t i = 0; i < state.players; ++i) {
        anyone = anyone || (i != player && state.wrestlers[i].out == 0);
    }
    bool found = false;
    Vec2 target;
    Fixed least;
    Fixed most_around;
    for (std::size_t i = 0; i < state.players; ++i) {
        if (i == player || (anyone && state.wrestlers[i].out != 0)) {
            continue;
        }
        const Vec2 to_other = state.wrestlers[i].position - state.wrestlers[player].position;
        // In steps of an eighth of a meter. Closer than that is a tie.
        Fixed far = Fixed::FromInt((Length(to_other) * Fixed::FromInt(8)).Raw() / Fixed::kOneRaw);
        // Ties go to whoever is further around the ring one way, so on the marks everyone gets
        // picked once.
        const Vec2 middle = -state.wrestlers[player].position;
        const Fixed around = middle.x * to_other.y - middle.y * to_other.x;
        if (aims) {
            const Vec2 at_other = Normalized(to_other);
            const Fixed ahead = Dot(aim, at_other);
            const Fixed aside = Abs(Dot({-aim.y, aim.x}, at_other));
            if (ahead <= Fixed() || aside > tuning.aim_width * ahead) {
                continue;
            }
            far = aside / ahead;
        }
        const bool ties = far == least && (around != most_around ? around > most_around : ComesFirst(to_other, target));
        if (!found || far < least || ties) {
            found = true;
            target = to_other;
            least = far;
            most_around = around;
        }
    }
    if (!found) {
        return aim;
    }
    const Vec2 at_other = Normalized(target);
    if (!aims) {
        return at_other;
    }
    return Normalized(aim + (at_other - aim) * Clamp(tuning.aim_pull, Fixed(), Fixed::FromInt(1)));
}

struct Report {
    EventList* events;
    void operator()(SimEvent::Type type, std::size_t player, Fixed strength, Vec2 position, Vec2 direction,
                    std::size_t other = SimEvent::kNobody) const {
        if (events != nullptr) {
            events->Add({type, static_cast<std::uint8_t>(player), static_cast<std::uint8_t>(other), strength,
                         position, direction});
        }
    }
};

// One tick on the rope: steer back in for long enough, or run out of time. WatchRope calls
// the fall when no ticks are left and the save isn't finished.
void Balance(Wrestler& wrestler, std::size_t player, const SimInput& input, const SimTuning& tuning,
             const Report& report) {
    // A belly that leans on them moves them, but gives them no speed to keep.
    wrestler.velocity = {};
    const Vec2 outward = Normalized(wrestler.position);
    if (Dot(StickDirection(input), outward) < -Fixed::FromRatio(1, 2)) {
        wrestler.save -= 1;
    }
    if (wrestler.save == 0) {
        wrestler.teeter = 0;
        wrestler.velocity = -(outward * (tuning.walk_speed / Fixed::FromInt(2)));
        report(SimEvent::Type::kSaved, player, Fixed(), wrestler.position, outward);
        return;
    }
    wrestler.teeter -= 1;
}

// Whether this launch, or the skid after it, has already gone past that player.
bool HasPassed(const Wrestler& wrestler, std::size_t player) { return (wrestler.passed >> player & 1U) != 0; }

// Whether a launch would hit this wrestler if they stood still.
bool IsInTheWay(const SimState& state, std::size_t player, const SimTuning& tuning) {
    const Fixed mine = BellyReach(state.wrestlers[player], tuning);
    const std::uint32_t lasts = ToTicks(tuning.launch_time);
    for (std::size_t i = 0; i < state.players; ++i) {
        const Wrestler& other = state.wrestlers[i];
        if (i == player || other.launch == 0 || other.launch > lasts || other.out != 0 || HasPassed(other, player)) {
            continue;
        }
        const Fixed reach = mine + BellyReach(other, tuning);
        const Vec2 to_me = state.wrestlers[player].position - other.position;
        const Vec2 way = Normalized(other.velocity);
        const Fixed ahead = Dot(way, to_me);
        const Fixed flies = Length(other.velocity) / kTicksPerSecondFixed *
                            Fixed::FromInt(static_cast<std::int32_t>(lasts - other.launch + 1));
        if (ahead > Fixed() && ahead < reach + flies && Abs(Dot({-way.y, way.x}, to_me)) < reach) {
            return true;
        }
    }
    return false;
}

// Whether the stick points at someone who is close enough to launch at them.
bool FacesSomeone(const SimState& state, std::size_t player, Vec2 stick, const SimTuning& tuning) {
    const Fixed near = BellyReach(state.wrestlers[player], tuning) + tuning.launch_full * tuning.launch_time;
    for (std::size_t i = 0; i < state.players; ++i) {
        const Vec2 to_other = state.wrestlers[i].position - state.wrestlers[player].position;
        if (i != player && state.wrestlers[i].out == 0 && Length(to_other) < near + BellyReach(state.wrestlers[i], tuning) &&
            Dot(Normalized(stick), Normalized(to_other)) >= tuning.block_aim) {
            return true;
        }
    }
    return false;
}

// Goes on with a block or a step. Returns true while it lasts.
bool KeepGuard(Wrestler& wrestler, std::size_t player, const SimTuning& tuning, const Report& report) {
    ++wrestler.guard;
    if (wrestler.guard <= ToTicks(wrestler.Steps() ? tuning.step_time : tuning.block_time)) {
        if (wrestler.Blocks()) {
            Skid(wrestler, tuning.skid_drag);
        }
        return true;
    }
    if (wrestler.Steps()) {
        // Lands on both feet.
        wrestler.velocity = wrestler.velocity * Fixed::FromRatio(3, 10);
    }
    if (wrestler.step == Wrestler::kBlock || wrestler.step == Wrestler::kStep) {
        wrestler.recover = ToTicks(tuning.open_time) + 1;
        report(SimEvent::Type::kGuardMissed, player, Fixed(), wrestler.position, {});
    }
    wrestler.guard = 0;
    wrestler.step = 0;
    return false;
}

// Everything a wrestler decides or does alone in one tick. Sets the velocity. The state from
// before the tick is there to look at the others, because some of them have acted already.
void Act(SimState& state, const SimState& before, std::size_t player, const SimInput& input, bool taps_guard,
         const SimTuning& tuning, const Report& report) {
    Wrestler& wrestler = state.wrestlers[player];
    if (wrestler.out != 0) {
        // Slows down fast enough to drop just past the rope, where everyone can see it.
        Skid(wrestler, tuning.skid_drag);
        return;
    }
    wrestler.counter -= wrestler.counter > 0 ? 1U : 0U;
    // A hit takes the balance away, so then they skid like anyone else.
    if (wrestler.teeter > 0 && wrestler.recover == 0) {
        Balance(wrestler, player, input, tuning, report);
        return;
    }
    if (wrestler.launch > 0) {
        if (++wrestler.launch <= ToTicks(tuning.launch_time)) {
            Skid(wrestler, tuning.launch_drag);
            return;
        }
        wrestler.launch = 0;
        wrestler.mega_launch = 0;
        wrestler.recover = ToTicks(tuning.miss_time + (wrestler.stumble != 0 ? tuning.stumble_time : Fixed())) + 1;
        report(SimEvent::Type::kMissed, player, Fixed(), wrestler.position, Normalized(wrestler.velocity));
    }
    if (wrestler.guard > 0 && KeepGuard(wrestler, player, tuning, report)) {
        return;
    }
    if (wrestler.recover > 0 && --wrestler.recover > 0) {
        Skid(wrestler, wrestler.stumble != 0 ? tuning.skid_drag * tuning.stumble_drag : tuning.skid_drag);
        return;
    }
    wrestler.stumble = 0;
    wrestler.passed = 0;

    const Vec2 stick = StickDirection(input);
    if (taps_guard) {
        const bool steps = Length(stick) >= Fixed::FromRatio(1, 4) && !FacesSomeone(before, player, stick, tuning);
        if (ToTicks(steps ? tuning.step_time : tuning.block_time) > 0) {
            wrestler.charge = 0;
            wrestler.guard = 1;
            const Vec2 way = steps ? Normalized(stick) : Vec2{};
            if (steps) {
                wrestler.step = IsInTheWay(before, player, tuning) ? Wrestler::kStepAway : Wrestler::kStep;
                wrestler.velocity = way * tuning.step_speed;
            } else {
                wrestler.step = Wrestler::kBlock;
                Skid(wrestler, tuning.skid_drag);
            }
            report(SimEvent::Type::kGuardStarted, player, Fixed(), wrestler.position, way);
            return;
        }
    }
    if ((input.buttons & SimInput::kBelly) != 0) {
        if (wrestler.charge == 0) {
            report(SimEvent::Type::kChargeStarted, player, Fixed(), wrestler.position, {});
        }
        const std::uint32_t full = std::max(ToTicks(tuning.charge_time), 1U);
        wrestler.charge = wrestler.counter > 0 ? full : std::min(wrestler.charge + 1, full);
        wrestler.counter = 0;
        Walk(wrestler, stick * tuning.walk_speed * tuning.charge_walk, tuning);
        return;
    }
    if (wrestler.charge > 0) {
        const Fixed share = ChargeShare(wrestler, tuning);
        const Vec2 direction = LaunchDirection(state, player, stick, tuning);
        wrestler.velocity = direction * (tuning.launch_tap + (tuning.launch_full - tuning.launch_tap) * share);
        wrestler.charge = 0;
        wrestler.launch = 1;
        report(SimEvent::Type::kLaunched, player, share, wrestler.position, direction);
        if (wrestler.mega > 0) {
            wrestler.mega_launch = 1;
            wrestler.velocity = wrestler.velocity * tuning.mega_speed;
            report(SimEvent::Type::kMegaLaunched, player, share, wrestler.position, direction);
        }
        return;
    }
    Walk(wrestler, stick * tuning.walk_speed, tuning);
}

// The way from one wrestler to another. When their middles almost touch, that line is too
// short to give a direction, so it takes the way they move instead.
Vec2 HitLine(const Wrestler& from, const Wrestler& to) {
    const Vec2 between = to.position - from.position;
    if (Length(between) >= Fixed::FromRatio(1, 100)) {
        return Normalized(between);
    }
    const Vec2 closing = from.velocity - to.velocity;
    return Length(closing) >= Fixed::FromRatio(1, 10) ? Normalized(closing) : Vec2{Fixed::FromInt(1), Fixed()};
}

// What all the bellies around one wrestler do to them in a tick. Adding these up gives the
// same result in any order.
struct Pushes {
    Vec2 shift;
    Vec2 push;
    Vec2 knock;
    Fixed damage;
    std::uint32_t recover = 0;
    std::uint32_t pause = 0;
    bool hit = false;
    // How many perfect blocks, dodges and bumps.
    std::uint32_t perfects = 0;
    // A launch went past them.
    bool past = false;
    // They blocked or dodged at the last moment, so a full charge is one press away.
    bool counter = false;
    // Their launch went past these, one bit for each, and past one of them at the last moment.
    std::uint32_t passed = 0;
    bool stumble = false;
    // Who hit them hardest, and how hard.
    std::size_t by = 0;
    Fixed hardest;
};

// One belly against another. It treats both the same way, so swapping them swaps the result.
// Reads the state and only writes to all, so every pair sees the same picture.
void Bump(const SimState& state, const std::array<bool, kMostPlayers>& frozen, std::size_t first,
          std::size_t second, const SimTuning& tuning, std::array<Pushes, kMostPlayers>& all, const Report& report) {
    const Fixed one = Fixed::FromInt(1);
    const std::array<std::size_t, 2> who = {first, second};
    std::array<Wrestler, 2> both = {state.wrestlers[first], state.wrestlers[second]};
    for (std::size_t i = 0; i < 2; ++i) {
        if (frozen[who[i]]) {
            // Their speed is for later. Now they are only in the way.
            both[i].velocity = {};
        }
    }
    const std::array<Fixed, 2> reach = {BellyReach(both[0], tuning), BellyReach(both[1], tuning)};
    const Fixed overlap = reach[0] + reach[1] - Length(both[1].position - both[0].position);
    const bool steps = both[0].Steps() || both[1].Steps();
    if (overlap + (steps ? tuning.step_reach : Fixed()) <= Fixed()) {
        return;
    }
    const Vec2 line = HitLine(both[0], both[1]);
    // The way to the other one, for each.
    const std::array<Vec2, 2> ahead = {line, -line};
    // After a dodge only a new launch is a hit.
    bool only_push = false;
    for (std::size_t i = 0; i < 2; ++i) {
        if (!HasPassed(both[i], who[1 - i])) {
            continue;
        }
        if (both[i].launch > 0 && both[1 - i].launch == 0) {
            // They go on through each other.
            return;
        }
        only_push = only_push || both[1 - i].launch == 0;
        // All that is left of the dodged one is someone in the way.
        both[i].velocity -= ahead[i] * Max(Dot(both[i].velocity, ahead[i]), Fixed());
        both[i].launch = 0;
        both[i].mega_launch = 0;
    }
    const std::uint32_t perfect = ToTicks(tuning.perfect_time);
    if (steps) {
        for (std::size_t i = 0; i < 2; ++i) {
            const Wrestler& other = both[1 - i];
            if (!both[i].Steps() || other.launch == 0 || Dot(other.velocity, ahead[1 - i]) <= Fixed()) {
                continue;
            }
            const bool timed = both[i].guard <= perfect;
            all[who[i]].past = true;
            all[who[i]].counter = all[who[i]].counter || timed;
            all[who[i]].perfects += timed ? 1U : 0U;
            all[who[1 - i]].stumble = all[who[1 - i]].stumble || timed;
            all[who[1 - i]].passed |= 1U << who[i];
            report(timed ? SimEvent::Type::kPerfectDodge : SimEvent::Type::kDodged, who[i], one, both[i].position,
                   ahead[i], who[1 - i]);
        }
        return;
    }
    std::array<Fixed, 2> toward;
    for (std::size_t i = 0; i < 2; ++i) {
        all[who[i]].shift -= ahead[i] * (overlap / Fixed::FromInt(2));
        toward[i] = Dot(both[i].velocity, ahead[i]);
    }
    const Fixed closing = toward[0] + toward[1];
    if (closing <= Fixed()) {
        return;
    }
    if (closing < tuning.hit_speed || only_push) {
        // Belly to belly, they go on together at the speed between theirs.
        for (std::size_t i = 0; i < 2; ++i) {
            all[who[i]].push -= ahead[i] * (closing / Fixed::FromInt(2));
        }
        return;
    }

    const std::array<Fixed, 2> brought = {Max(toward[0], Fixed()), Max(toward[1], Fixed())};
    const Fixed total = brought[0] + brought[1];
    std::array<Fixed, 2> share;
    std::array<Fixed, 2> counts;
    std::array<bool, 2> fresh{};
    for (std::size_t i = 0; i < 2; ++i) {
        share[i] = brought[i] / total;
        counts[i] = share[i] * (both[i].launch > 0 ? one : tuning.walk_power);
        fresh[i] = both[i].launch > 0 && both[i].launch <= ToCount(tuning.bump_window);
    }
    const Fixed power = closing * (counts[0] + counts[1]);
    const Fixed pop = tuning.smallest_pop + power * tuning.bounce;

    // Where the bellies met, the same seen from either side. A bigger one gets further.
    const Vec2 middle = both[0].position + (both[1].position - both[0].position) * Fixed::FromRatio(1, 2) +
                        line * ((reach[0] - reach[1]) * Fixed::FromRatio(1, 2));
    std::size_t driver = brought[1] > brought[0] ? 1 : 0;
    // Who hit cleanly, or 2 for nobody. Two who bring exactly the same are even.
    std::size_t clean = brought[0] == brought[1] || both[driver].launch == 0 ? 2 : driver;
    bool bumped = false;
    for (std::size_t i = 0; i < 2; ++i) {
        if (fresh[i] && both[1 - i].launch > 0 && !fresh[1 - i]) {
            driver = i;
            clean = i;
            bumped = true;
            all[who[i]].perfects += 1;
            share[i] = tuning.bump_return - tuning.recoil;
            share[1 - i] = tuning.bump_keep - tuning.recoil;
            report(SimEvent::Type::kPerfectBump, who[i], one, both[i].position, ahead[i], who[1 - i]);
            break;
        }
    }
    // A block takes most of it, and a perfect one all of it. The launcher bounces off.
    std::array<bool, 2> perfectly{};
    for (std::size_t i = 0; i < 2; ++i) {
        if (!both[i].Blocks()) {
            continue;
        }
        clean = 2;
        perfectly[i] = both[1 - i].launch > 0 && both[i].guard <= perfect;
        all[who[i]].counter = all[who[i]].counter || perfectly[i];
        all[who[i]].perfects += perfectly[i] ? 1U : 0U;
        share[1 - i] = (perfectly[i] ? Fixed() : tuning.block_keep) - tuning.recoil;
        if (!both[1 - i].Blocks()) {
            share[i] = (perfectly[i] ? tuning.perfect_return : tuning.block_return) - tuning.recoil;
        }
        if (both[1 - i].launch > 0) {
            report(perfectly[i] ? SimEvent::Type::kPerfectBlock : SimEvent::Type::kBlocked, who[i], one,
                   both[i].position, ahead[i], who[1 - i]);
        }
    }
    Fixed strength = tuning.launch_full > Fixed() ? power / tuning.launch_full : one;
    // A launch with a mega belly hits that much harder. Whoever launched it only feels that when it
    // comes back at them.
    std::array<Fixed, 2> times = {one, one};
    for (std::size_t i = 0; i < 2; ++i) {
        if (both[i].mega_launch != 0 && both[1 - i].Blocks()) {
            // The rest of such a launch gets through a block. A perfect one sends it back.
            times[perfectly[1 - i] ? i : 1 - i] = tuning.mega_power;
            strength = strength * Max(tuning.mega_power, one);
        }
        if (both[i].mega_launch == 0 || clean == 2) {
            continue;
        }
        const std::size_t flies = 1 - clean;
        if (clean == i || bumped) {
            times[flies] = tuning.mega_power;
            strength = strength * Max(tuning.mega_power, one);
            report(SimEvent::Type::kMegaHit, who[clean], strength, middle, ahead[clean], who[flies]);
            break;
        }
    }
    report(SimEvent::Type::kBellyHit, who[driver], strength, middle, ahead[driver], who[1 - driver]);

    for (std::size_t i = 0; i < 2; ++i) {
        const Fixed fresh_knock = Max(pop * times[i] * (tuning.recoil + share[1 - i]), Fixed());
        const Fixed knock = fresh_knock * (one + Damage(both[i]));
        Pushes& mine = all[who[i]];
        const Vec2 from = both[1 - i].position;
        if (!mine.hit || knock > mine.hardest ||
            (knock == mine.hardest && ComesFirst(from, state.wrestlers[mine.by].position))) {
            mine.by = who[1 - i];
            mine.hardest = knock;
        }
        mine.hit = true;
        mine.knock -= ahead[i] * knock;
        if (clean != i && !perfectly[i]) {
            // Whoever hit cleanly or timed it perfectly only feels their own recoil.
            mine.damage += fresh_knock * tuning.damage_gain;
        }
        mine.recover = std::max(mine.recover, ToTicks(knock * tuning.stun) + 1);
        mine.pause = std::max(
            mine.pause, ToCount(tuning.pause_least + (tuning.pause_most - tuning.pause_least) * Min(strength, one)));
    }
}

std::uint32_t GrowTicks(const SimTuning& tuning) { return std::max(ToTicks(tuning.mega_grow), 1U); }

// Bigger while the mega belly lasts, also for a launch that is still on its way, and then back.
void Grow(Wrestler& wrestler, bool frozen, const SimTuning& tuning) {
    if (frozen || wrestler.out != 0) {
        return;
    }
    if (wrestler.mega > 0 || wrestler.mega_launch != 0) {
        wrestler.grown = std::min(wrestler.grown + 1, GrowTicks(tuning));
    } else if (wrestler.grown > 0) {
        wrestler.grown -= 1;
    }
}

// Every pair of bellies at once.
void BumpAll(SimState& state, const std::array<bool, kMostPlayers>& frozen, const SimTuning& tuning,
             const Report& report) {
    std::array<Pushes, kMostPlayers> all{};
    for (std::size_t i = 0; i < state.players; ++i) {
        for (std::size_t other = i + 1; other < state.players; ++other) {
            // Two who are frozen wait for each other. Whoever is out is out of reach.
            if (!(frozen[i] && frozen[other]) && state.wrestlers[i].out == 0 && state.wrestlers[other].out == 0) {
                Bump(state, frozen, i, other, tuning, all, report);
            }
        }
    }
    for (std::size_t i = 0; i < state.players; ++i) {
        Wrestler& wrestler = state.wrestlers[i];
        const Pushes& mine = all[i];
        wrestler.position += mine.shift;
        if (mine.past) {
            wrestler.step = Wrestler::kStepPast;
        }
        wrestler.passed |= mine.passed;
        if (mine.stumble) {
            wrestler.stumble = 1;
        }
        if (mine.counter) {
            wrestler.counter = ToTicks(tuning.counter_time);
        }
        const std::uint32_t needed = PerfectsNeeded(tuning);
        if (needed > 0 && wrestler.mega == 0) {
            wrestler.perfects += mine.perfects;
            if (wrestler.perfects >= needed) {
                wrestler.perfects = 0;
                wrestler.mega = MegaTicks(tuning);
                report(SimEvent::Type::kMegaStarted, i, Fixed::FromInt(1), wrestler.position, {});
            }
        }
        if (!mine.hit) {
            if (!frozen[i]) {
                wrestler.velocity += mine.push;
            }
            continue;
        }
        // Someone hit during a freeze still has the first knock coming.
        wrestler.velocity = frozen[i] ? wrestler.velocity + mine.knock : mine.knock;
        wrestler.charge = 0;
        wrestler.launch = 0;
        wrestler.mega_launch = 0;
        wrestler.guard = 0;
        wrestler.step = 0;
        wrestler.stumble = 0;
        wrestler.passed = 0;
        wrestler.recover = std::max(frozen[i] ? wrestler.recover : 0U, mine.recover);
        wrestler.damage = Min(wrestler.damage + mine.damage, tuning.damage_most);
        wrestler.pause = std::max(wrestler.pause, mine.pause);
        wrestler.hit_by = static_cast<std::uint32_t>(mine.by) + 1;
    }
}

// Keeps whoever won the round inside while the next one is on its way.
void StayInRing(Wrestler& wrestler, Fixed ring_radius) {
    if (Length(wrestler.position) <= ring_radius) {
        return;
    }
    const Vec2 outward = Normalized(wrestler.position);
    wrestler.position = outward * ring_radius;
    const Fixed outward_speed = Dot(wrestler.velocity, outward);
    if (outward_speed > Fixed()) {
        wrestler.velocity -= outward * outward_speed;
    }
}

// Decides at the end of a tick whether this wrestler is out or starts to teeter. Returns true
// when they fell.
bool WatchRope(SimState& state, std::size_t player, bool frozen, bool dropped, const SimTuning& tuning, const Report& report) {
    Wrestler& wrestler = state.wrestlers[player];
    const Fixed ring_radius = RingNow(state, tuning).radius;
    const Fixed distance = Length(wrestler.position);
    // The floor went from under them.
    bool falls = dropped && distance > ring_radius;
    if (wrestler.out != 0 || (!falls && (frozen || wrestler.pause > 0))) {
        // Let a hit be seen first. They cross when the freeze is over.
        return false;
    }
    const Vec2 outward = Normalized(wrestler.position);
    const Fixed speed = Dot(wrestler.velocity, outward);
    const bool teetering = wrestler.save > 0;
    if (falls) {
        // Nothing left to save.
    } else if (teetering) {
        // Out of time, hit outward at any speed, or leaned on until they are 5 cm over.
        const bool hit = wrestler.recover > 0;
        falls = wrestler.teeter == 0 || (hit && speed > Fixed()) ||
                distance > ring_radius + Fixed::FromRatio(5, 100);
        if (!falls && hit) {
            // Hit back into the ring.
            wrestler.teeter = 0;
            wrestler.save = 0;
        }
    } else if (distance > ring_radius && speed >= Fixed()) {
        // Someone on the way back in is fine, even a little past the rope.
        // Nobody jumps out by themselves, so a step over it is a teeter, the hardest one.
        falls = speed > tuning.teeter_speed && !wrestler.Steps();
        if (!falls) {
            const Fixed share =
                tuning.teeter_speed > Fixed() ? Min(Max(speed, Fixed()) / tuning.teeter_speed, Fixed::FromInt(1)) : Fixed();
            wrestler.save =
                std::max(ToTicks(tuning.save_least + (tuning.save_most - tuning.save_least) * share), 1U);
            wrestler.teeter = std::max(ToTicks(tuning.teeter_time), 1U);
            wrestler.position = outward * ring_radius;
            wrestler.velocity = {};
            wrestler.charge = 0;
            wrestler.launch = 0;
            wrestler.mega_launch = 0;
            wrestler.guard = 0;
            wrestler.step = 0;
            wrestler.counter = 0;
            wrestler.stumble = 0;
            wrestler.passed = 0;
            wrestler.recover = 0;
            report(SimEvent::Type::kTeeterStarted, player, share, wrestler.position, outward);
        }
    }
    if (!falls) {
        return false;
    }
    wrestler.out = 1;
    wrestler.teeter = 0;
    wrestler.save = 0;
    report(SimEvent::Type::kRingOut, player, speed, wrestler.position, outward,
           wrestler.hit_by > 0 ? wrestler.hit_by - 1 : SimEvent::kNobody);
    return true;
}

// Moves the clock of the round on by a tick. Returns true when the edge drops in it.
bool MoveEdge(SimState& state, const SimTuning& tuning, const Report& report) {
    const Ring before = RingNow(state, tuning);
    state.clock += 1;
    const Ring now = RingNow(state, tuning);
    if (now.warns && !before.warns) {
        report(SimEvent::Type::kEdgeWarning, 0, now.next, {}, {});
    }
    if (now.radius < before.radius) {
        report(SimEvent::Type::kEdgeDropped, 0, now.radius, {}, {});
        return true;
    }
    return false;
}

// When the drop in this tick would take everyone who still stands, whoever is closest to the
// middle stays, so the last small ring always finds a winner. Nobody if that is a tie, or if
// someone stands on what is left.
std::size_t LastOnTheEdge(const SimState& state, const SimTuning& tuning) {
    const Fixed ring_radius = RingNow(state, tuning).radius;
    std::size_t closest = SimEvent::kNobody;
    Fixed least;
    for (std::size_t i = 0; i < state.players; ++i) {
        if (state.wrestlers[i].out != 0) {
            continue;
        }
        const Fixed distance = Length(state.wrestlers[i].position);
        if (distance <= ring_radius) {
            return SimEvent::kNobody;
        }
        if (least == Fixed() || distance < least) {
            closest = i;
            least = distance;
        } else if (distance == least) {
            closest = SimEvent::kNobody;
        }
    }
    return closest;
}

// The round is over when one is left standing, or none.
void EndRound(SimState& state, const SimTuning& tuning, const Report& report) {
    std::uint32_t standing = 0;
    for (std::size_t i = 0; i < state.players; ++i) {
        standing += state.wrestlers[i].out == 0 ? 1U : 0U;
    }
    if (standing > 1) {
        return;
    }
    state.reset = std::max(ToTicks(tuning.reset_time), 1U);
    for (std::size_t i = 0; i < state.players; ++i) {
        Wrestler& wrestler = state.wrestlers[i];
        wrestler.teeter = 0;
        wrestler.save = 0;
        if (wrestler.out != 0) {
            continue;
        }
        wrestler.wins += 1;
        const std::uint32_t needed = WinsNeeded(state.players, tuning);
        if (needed > 0 && wrestler.wins >= needed) {
            state.won_by = static_cast<std::uint32_t>(i) + 1;
            report(SimEvent::Type::kMatchWon, i, Fixed::FromInt(1), wrestler.position, {});
        }
    }
}

// Back to the marks, with only the clock, the players, the score and what they have of
// mega belly kept. After a won match those last two go as well.
void StartRound(SimState& state, const SimTuning& tuning, const Report& report) {
    SimState fresh = StartMatch(state.players, tuning);
    fresh.tick = state.tick;
    if (state.won_by == 0) {
        fresh.countdown = ToTicks(tuning.countdown_time);
        for (std::size_t i = 0; i < state.players; ++i) {
            fresh.wrestlers[i].wins = state.wrestlers[i].wins;
            fresh.wrestlers[i].perfects = state.wrestlers[i].perfects;
            // Only one that nobody has seen in use yet.
            const bool unused = state.wrestlers[i].mega >= MegaTicks(tuning);
            fresh.wrestlers[i].mega = unused ? state.wrestlers[i].mega : 0;
            fresh.wrestlers[i].grown = unused ? state.wrestlers[i].grown : 0;
        }
    }
    state = fresh;
    report(SimEvent::Type::kRoundStarted, 0, Fixed(), {}, {});
}

// After a won match: a new one starts when everyone has pressed the belly button. It has to go
// down after the pause, so the last launch of the match doesn't count as an answer.
void AskForRematch(SimState& state, const SimInputs& inputs, const SimTuning& tuning, const Report& report) {
    std::uint32_t held = 0;
    for (std::size_t i = 0; i < state.players; ++i) {
        const std::uint32_t bit = 1U << i;
        held |= (inputs[i].buttons & SimInput::kBelly) != 0 ? bit : 0U;
        if (state.reset == 0 && (held & ~state.held & ~state.ready & bit) != 0) {
            state.ready |= bit;
            report(SimEvent::Type::kReady, i, Fixed(), state.wrestlers[i].position, {});
        }
    }
    state.held = held;
    if (state.ready == (1U << state.players) - 1) {
        StartRound(state, tuning, report);
    }
}

}  // namespace

std::uint32_t WinsNeeded(std::uint32_t players, const SimTuning& tuning) {
    return ToCount(players > 2 ? tuning.wins_for_more : tuning.wins_for_two);
}

Fixed RingRadius(std::uint32_t players, const SimTuning& tuning) {
    const std::uint32_t more = players > 2 ? players - 2 : 0;
    return tuning.ring_radius + tuning.ring_extra * Fixed::FromInt(static_cast<std::int32_t>(more));
}

Ring RingNow(const SimState& state, const SimTuning& tuning) {
    const Fixed full = RingRadius(state.players, tuning);
    Ring ring{full, full, 0, false};
    const std::uint32_t after = ToTicks(tuning.shrink_after);
    if (after == 0 || tuning.shrink_step <= Fixed()) {
        return ring;
    }
    const std::uint32_t first = after + ToTicks(tuning.shrink_extra) * (state.players - 2);
    const std::uint32_t every = std::max(ToTicks(tuning.shrink_every), 1U);
    const std::uint32_t drops = state.clock < first ? 0 : 1 + (state.clock - first) / every;
    const auto after_drops = [&](std::uint32_t count) {
        // No ring takes this many, and the product stays in range.
        const Fixed gone = tuning.shrink_step * Fixed::FromInt(static_cast<std::int32_t>(std::min(count, 1000U)));
        return Max(full - gone, Min(tuning.shrink_least, full));
    };
    ring.radius = after_drops(drops);
    ring.next = after_drops(drops + 1);
    if (ring.next < ring.radius) {
        ring.drop_in = first + drops * every - state.clock;
        ring.warns = ring.drop_in <= ToTicks(tuning.shrink_warning);
    }
    return ring;
}

SimState StartState(std::uint32_t players) {
    const auto at = [](std::int32_t x, std::int32_t y) {
        return Vec2{Fixed::FromRatio(x, 100), Fixed::FromRatio(y, 100)};
    };
    SimState state;
    state.players = std::min(std::max(players, 2U), static_cast<std::uint32_t>(kMostPlayers));
    std::array<Wrestler, kMostPlayers>& all = state.wrestlers;
    if (state.players == 2) {
        all[0].position = at(-220, 0);
        all[1].position = at(220, 0);
    } else if (state.players == 3) {
        all[0].position = at(-220, -127);
        all[1].position = at(220, -127);
        all[2].position = at(0, 254);
    } else {
        all[0].position = at(-215, -215);
        all[1].position = at(215, -215);
        all[2].position = at(-215, 215);
        all[3].position = at(215, 215);
    }
    return state;
}

SimState StartMatch(std::uint32_t players, const SimTuning& tuning) {
    SimState state = StartState(players);
    state.countdown = ToTicks(tuning.countdown_time + tuning.countdown_first);
    return state;
}

std::uint32_t PerfectsNeeded(const SimTuning& tuning) { return ToCount(tuning.perfects_needed); }

std::uint32_t MegaTicks(const SimTuning& tuning) { return std::max(ToTicks(tuning.mega_time), 1U); }

Fixed MegaSize(const Wrestler& wrestler, const SimTuning& tuning) {
    const Fixed one = Fixed::FromInt(1);
    const std::uint32_t full = GrowTicks(tuning);
    const Fixed share = Fixed::FromRatio(static_cast<std::int32_t>(std::min(wrestler.grown, full)), static_cast<std::int32_t>(full));
    // Starts and ends softly.
    const Fixed eased = share * share * (Fixed::FromInt(3) - share * Fixed::FromInt(2));
    return one + (tuning.mega_size - one) * eased;
}

Fixed Damage(const Wrestler& wrestler) { return wrestler.damage; }

Fixed BellyReach(const Wrestler& wrestler, const SimTuning& tuning) {
    return tuning.belly_radius * MegaSize(wrestler, tuning);
}

Fixed ChargeShare(const Wrestler& wrestler, const SimTuning& tuning) {
    const std::uint32_t full = ToTicks(tuning.charge_time);
    if (full <= 1) {
        return Fixed::FromInt(wrestler.charge > 0 ? 1 : 0);
    }
    // The first tick is a tap, which has no charge yet.
    const std::uint32_t held = std::min(std::max(wrestler.charge, 1U), full);
    return Fixed::FromRatio(static_cast<std::int32_t>(held - 1), static_cast<std::int32_t>(full - 1));
}

SimState Step(const SimState& state, const SimInputs& inputs, const SimTuning& tuning, EventList* events) {
    const Report report{events};
    SimState next = state;
    next.tick += 1;
    std::array<bool, kMostPlayers> taps_guard{};
    for (std::size_t i = 0; i < next.players; ++i) {
        const bool held = (inputs[i].buttons & SimInput::kGuard) != 0;
        taps_guard[i] = held && next.wrestlers[i].guard_held == 0;
        next.wrestlers[i].guard_held = held ? 1U : 0U;
    }
    if (next.countdown > 0) {
        next.countdown -= 1;
        if (next.countdown == 0) {
            report(SimEvent::Type::kGo, 0, Fixed(), {}, {});
        }
        return next;
    }
    // Everyone acts on the same picture: nobody sees where another one went in this tick.
    std::array<bool, kMostPlayers> frozen{};
    for (std::size_t i = 0; i < next.players; ++i) {
        frozen[i] = next.wrestlers[i].pause > 0;
        if (frozen[i]) {
            next.wrestlers[i].pause -= 1;
        } else {
            Act(next, state, i, inputs[i], taps_guard[i], tuning, report);
        }
    }
    for (std::size_t i = 0; i < next.players; ++i) {
        if (!frozen[i]) {
            next.wrestlers[i].position += next.wrestlers[i].velocity / kTicksPerSecondFixed;
        }
    }
    if (next.reset == 0 && next.won_by == 0) {
        for (std::size_t i = 0; i < next.players; ++i) {
            Wrestler& wrestler = next.wrestlers[i];
            const bool runs = wrestler.mega_launch != 0 || wrestler.mega < MegaTicks(tuning);
            if (runs && wrestler.mega > 0 && wrestler.out == 0 && !frozen[i] && --wrestler.mega == 0) {
                report(SimEvent::Type::kMegaEnded, i, Fixed(), wrestler.position, {});
            }
            Grow(wrestler, frozen[i], tuning);
        }
        const bool dropped = MoveEdge(next, tuning, report);
        BumpAll(next, frozen, tuning, report);
        const std::size_t stays = dropped ? LastOnTheEdge(next, tuning) : SimEvent::kNobody;
        bool fell = false;
        for (std::size_t i = 0; i < next.players; ++i) {
            fell = (i != stays && WatchRope(next, i, frozen[i], dropped, tuning, report)) || fell;
        }
        if (fell) {
            EndRound(next, tuning, report);
        }
        return next;
    }

    // The round is over. Whoever won it may walk around until the next one.
    const Fixed ring_radius = RingNow(next, tuning).radius;
    for (std::size_t i = 0; i < next.players; ++i) {
        if (next.wrestlers[i].out == 0) {
            StayInRing(next.wrestlers[i], ring_radius);
        }
    }
    if (next.reset > 0) {
        next.reset -= 1;
        if (next.reset == 0 && next.won_by == 0) {
            StartRound(next, tuning, report);
            return next;
        }
    }
    if (next.won_by > 0) {
        AskForRematch(next, inputs, tuning, report);
    }
    return next;
}

std::uint64_t HashState(const SimState& state) {
    Hasher hasher;
    VisitFields(state, hasher);
    return hasher.Result();
}

}  // namespace sumo
