// The second button: blocks and sidesteps.
#include <algorithm>

#include "Match.h"
#include "Test.h"
#include "sumo/KnownHashes.h"
#include "sumo/Random.h"

using namespace sumo;

namespace {

using Type = SimEvent::Type;

const Fixed kReach = SimTuning().belly_radius * Fixed::FromInt(2);
const Fixed kFull = SimTuning().launch_full;

SimInput Guard(int x = 0, int y = 0) {
    SimInput input = Stick(x, y);
    input.buttons = SimInput::kGuard;
    return input;
}

int Ticks(Fixed seconds) {
    return (seconds * Fixed::FromInt(kTicksPerSecond) + Fixed::FromRatio(1, 2)).Raw() / Fixed::kOneRaw;
}

int Count(const std::vector<SimEvent>& seen, Type type) {
    return static_cast<int>(
        std::count_if(seen.begin(), seen.end(), [type](const SimEvent& event) { return event.type == type; }));
}

SimEvent Find(const std::vector<SimEvent>& seen, Type type) {
    const auto found =
        std::find_if(seen.begin(), seen.end(), [type](const SimEvent& event) { return event.type == type; });
    CHECK(found != seen.end());
    return found == seen.end() ? SimEvent() : *found;
}

// Red on the left launches at blue, and gets there after this many ticks.
SimState Coming(int ticks, Fixed speed = kFull) {
    SimState state;
    state.wrestlers[0].velocity.x = speed;
    state.wrestlers[0].launch = 1;
    state.wrestlers[1].position.y = Fixed::FromInt(-900);
    // How far a launch gets in that time, less half of the last tick.
    const Fixed before = Run(state, {}, ticks - 1, OpenGround()).wrestlers[0].position.x;
    const Fixed after = Run(state, {}, ticks, OpenGround()).wrestlers[0].position.x;
    state.wrestlers[0].position.x = -(kReach + (before + after) / Fixed::FromInt(2));
    state.wrestlers[1].position.y = {};
    return state;
}

struct Met {
    SimState after;
    std::vector<SimEvent> seen;
};

// Blue taps, and red arrives this many ticks later. Stops on the tick they meet.
Met Meet(int ticks, SimInput tap, const SimTuning& tuning = OpenGround(), Fixed speed = kFull, bool super = false) {
    Met met;
    SimState state = Coming(ticks, speed);
    state.wrestlers[0].super = super ? 1 : 0;
    state = Run(state, {SimInput{}, tap}, 1, tuning, &met.seen);
    met.after = ticks > 1 ? Run(state, {}, ticks - 1, tuning, &met.seen) : state;
    return met;
}

Fixed Flight(const Met& met, std::size_t player) {
    const SimState rest = Run(met.after, {}, 300, OpenGround());
    return Length(rest.wrestlers[player].position - met.after.wrestlers[player].position);
}

}  // namespace

TEST(Guard, ABlockTakesMostOfTheHitAndSendsTheLauncherBack) {
    const Met open = Meet(12, {});
    const Met block = Meet(12, Guard());
    CHECK_EQ(Count(block.seen, Type::kBlocked), 1);
    CHECK_EQ(Count(block.seen, Type::kPerfectBlock), 0);
    CHECK_EQ(Count(block.seen, Type::kBellyHit), 1);
    CHECK_EQ(Find(block.seen, Type::kBlocked).player, 1);
    CHECK_EQ(Find(block.seen, Type::kBlocked).other, 0);
    CHECK(Flight(block, 1) > Fixed());
    CHECK(Flight(block, 1) * Fixed::FromInt(3) < Flight(open, 1));
    CHECK(block.after.wrestlers[0].velocity.x < Fixed());
    CHECK(Flight(block, 0) > Flight(block, 1) * Fixed::FromInt(2));
}

TEST(Guard, APerfectBlockTakesAllOfItAndGivesACounter) {
    const Met met = Meet(4, Guard());
    CHECK_EQ(Count(met.seen, Type::kPerfectBlock), 1);
    CHECK_EQ(Count(met.seen, Type::kBlocked), 0);
    CHECK_EQ(Speed(met.after.wrestlers[1]), Fixed());
    CHECK(Flight(met, 0) > Flight(Meet(12, Guard()), 0));
    // A short press now is a full launch, long before red can do anything.
    std::vector<SimEvent> seen;
    SimState state = met.after;
    int waited = 0;
    while (state.wrestlers[1].pause > 0 || state.wrestlers[1].recover > 0) {
        state = Run(state, {}, 1, OpenGround());
        ++waited;
    }
    CHECK(waited < 20);
    state = Run(state, {SimInput{}, Stick(-127, 0, true)}, 1, OpenGround());
    state = Run(state, {SimInput{}, Stick(-127, 0)}, 1, OpenGround(), &seen);
    CHECK_EQ(Count(seen, Type::kLaunched), 1);
    CHECK_EQ(Find(seen, Type::kLaunched).strength, Fixed::FromInt(1));
    CHECK(state.wrestlers[0].recover > 0);
    // Only the first press is free.
    CHECK_EQ(state.wrestlers[1].counter, 0U);
}

TEST(Guard, TheTimeOfTheTapDecides) {
    const SimTuning tuning = OpenGround();
    const int perfect = Ticks(tuning.perfect_time);
    CHECK_EQ(Count(Meet(perfect, Guard()).seen, Type::kPerfectBlock), 1);
    CHECK_EQ(Count(Meet(perfect + 1, Guard()).seen, Type::kPerfectBlock), 0);
    CHECK_EQ(Count(Meet(perfect + 1, Guard()).seen, Type::kBlocked), 1);
    // Too late: red is already there.
    SimState state = Coming(1);
    std::vector<SimEvent> seen;
    state = Run(state, {}, 1, tuning, &seen);
    state = Run(state, {SimInput{}, Guard()}, 1, tuning, &seen);
    CHECK_EQ(Count(seen, Type::kGuardStarted), 0);
    CHECK(Speed(state.wrestlers[1]) > Fixed() || state.wrestlers[1].pause > 0);
}

TEST(Guard, ALaunchGoesPastAStep) {
    const Met met = Meet(3, Guard(0, 127));
    CHECK_EQ(Count(met.seen, Type::kPerfectDodge), 1);
    CHECK_EQ(Find(met.seen, Type::kPerfectDodge).player, 1);
    CHECK_EQ(Find(met.seen, Type::kPerfectDodge).other, 0);
    CHECK_EQ(Count(met.seen, Type::kBellyHit), 0);
    // Red goes on as if nobody were there.
    SimState alone = Coming(3);
    alone.wrestlers[1].position.y = Fixed::FromInt(-900);
    alone = Run(alone, {}, 3, OpenGround());
    CHECK_EQ(met.after.wrestlers[0].position.x, alone.wrestlers[0].position.x);
    CHECK_EQ(met.after.wrestlers[0].velocity.x, alone.wrestlers[0].velocity.x);
    std::vector<SimEvent> later;
    const SimState rest = Run(met.after, {}, 40, OpenGround(), &later);
    CHECK_EQ(Count(later, Type::kBellyHit), 0);
    CHECK_EQ(Count(later, Type::kPerfectDodge) + Count(later, Type::kDodged), 0);
    CHECK_EQ(Count(later, Type::kGuardMissed), 0);
    CHECK_EQ(Count(later, Type::kMissed), 1);
    CHECK(rest.wrestlers[0].position.x > rest.wrestlers[1].position.x);
}

TEST(Guard, AfterAPerfectDodgeTheLauncherStumblesOn) {
    const auto run = [](bool perfect) {
        SimState state = Coming(3);
        state.wrestlers[1].guard = perfect ? 1 : 9;
        state.wrestlers[1].step = Wrestler::kStepAway;
        state.wrestlers[1].velocity.y = SimTuning().step_speed;
        std::vector<SimEvent> seen;
        int helpless = 0;
        for (int tick = 0; tick < 200; ++tick) {
            state = Run(state, {}, 1, OpenGround(), &seen);
            helpless += state.wrestlers[0].launch > 0 || state.wrestlers[0].recover > 0 ? 1 : 0;
        }
        CHECK_EQ(Count(seen, perfect ? Type::kPerfectDodge : Type::kDodged), 1);
        CHECK_EQ(state.wrestlers[0].stumble, 0U);
        return std::make_pair(helpless, state.wrestlers[0].position.x);
    };
    const auto perfect = run(true);
    const auto normal = run(false);
    CHECK(perfect.first >= normal.first + Ticks(SimTuning().stumble_time) - 1);
    CHECK(perfect.second > normal.second + Fixed::FromRatio(1, 2));
}

TEST(Guard, ATapThatMeetsNothingLeavesYouOpen) {
    for (const SimInput tap : {Guard(), Guard(127, 0)}) {
        const Fixed lasts = tap.move_x == 0 ? SimTuning().block_time : SimTuning().step_time;
        std::vector<SimEvent> seen;
        SimState state = Run(RedAlone(), {tap}, 1, OpenGround(), &seen);
        // The belly button does nothing until it's over.
        state = Run(state, {Stick(0, 0, true)}, Ticks(lasts) + Ticks(SimTuning().open_time) - 1, OpenGround(), &seen);
        CHECK_EQ(Count(seen, Type::kGuardMissed), 1);
        CHECK_EQ(Count(seen, Type::kChargeStarted), 0);
        CHECK_EQ(state.wrestlers[0].charge, 0U);
        state = Run(state, {Stick(0, 0, true)}, 4, OpenGround(), &seen);
        CHECK_EQ(Count(seen, Type::kChargeStarted), 1);
    }
}

TEST(Guard, AHitOnSomeoneWhoIsOpenLandsInFull) {
    SimState state = Coming(2);
    state.wrestlers[1].recover = 10;
    std::vector<SimEvent> seen;
    state = Run(state, {SimInput{}, Guard()}, 2, OpenGround(), &seen);
    CHECK_EQ(Count(seen, Type::kBellyHit), 1);
    CHECK_EQ(Count(seen, Type::kGuardStarted) + Count(seen, Type::kBlocked) + Count(seen, Type::kPerfectBlock), 0);
}

TEST(Guard, HoldingTheButtonIsOneTap) {
    std::vector<SimEvent> seen;
    SimState state = Run(RedAlone(), {Guard()}, 300, OpenGround(), &seen);
    CHECK_EQ(Count(seen, Type::kGuardStarted), 1);
    // Nor does holding it through the countdown block when the round starts.
    SimTuning tuning = OpenGround();
    tuning.countdown_time = Fixed::FromInt(1);
    state = StartMatch(2, tuning);
    seen.clear();
    state = Run(state, {Guard()}, 90, tuning, &seen);
    CHECK_EQ(Count(seen, Type::kGo), 1);
    CHECK_EQ(Count(seen, Type::kGuardStarted), 0);
}

TEST(Guard, ATapGivesUpTheCharge) {
    SimState state = Run(RedAlone(), {Stick(0, 0, true)}, 20, OpenGround());
    CHECK_EQ(state.wrestlers[0].charge, 20U);
    SimInput both = Stick(0, 0, true);
    both.buttons |= SimInput::kGuard;
    std::vector<SimEvent> seen;
    state = Run(state, {both}, 1, OpenGround(), &seen);
    CHECK_EQ(state.wrestlers[0].charge, 0U);
    CHECK(state.wrestlers[0].Blocks());
    state = Run(state, {}, 60, OpenGround(), &seen);
    CHECK_EQ(Count(seen, Type::kLaunched), 0);
}

TEST(Guard, WalkingIntoABlockIsNoPerfectOne) {
    SimState state = Coming(2, SimTuning().hit_speed * Fixed::FromInt(2));
    state.wrestlers[0].launch = 0;
    state.wrestlers[1].guard = 1;
    std::vector<SimEvent> seen;
    state = Run(state, {Stick(127, 0)}, 3, OpenGround(), &seen);
    CHECK_EQ(Count(seen, Type::kBellyHit), 1);
    CHECK_EQ(Count(seen, Type::kPerfectBlock) + Count(seen, Type::kBlocked), 0);
    CHECK_EQ(state.wrestlers[1].counter, 0U);
}

TEST(Guard, ARidiculousLaunchGetsThroughABlockButNotAPerfectOne) {
    const Fixed calm = Flight(Meet(12, Guard()), 1);
    const Met block = Meet(12, Guard(), OpenGround(), kFull, true);
    CHECK(Flight(block, 1) > calm * Fixed::FromRatio(3, 2));
    const Met perfect = Meet(4, Guard(), OpenGround(), kFull, true);
    CHECK_EQ(Speed(perfect.after.wrestlers[1]), Fixed());
    CHECK(Flight(perfect, 0) > Flight(Meet(4, Guard()), 0) * Fixed::FromRatio(3, 2));
}

// Nobody loses by the step alone, however close to the rope.
TEST(Guard, AStepOverTheRopeIsATeeter) {
    SimState state = RedAlone();
    state.wrestlers[1].position = {Fixed(), Fixed::FromInt(-1)};
    state.wrestlers[0].position = {Fixed(), SimTuning().ring_radius - kSmall};
    std::vector<SimEvent> seen;
    state = Run(state, {Guard(0, 127)}, 2, {}, &seen);
    CHECK_EQ(Count(seen, Type::kTeeterStarted), 1);
    CHECK_EQ(Count(seen, Type::kRingOut), 0);
    CHECK_EQ(state.wrestlers[0].guard, 0U);
    state = Run(state, {Stick(0, -127)}, 240, {}, &seen);
    CHECK_EQ(Count(seen, Type::kRingOut), 0);
}

TEST(Guard, TurnedOffTheButtonDoesNothing) {
    SimTuning tuning = OpenGround();
    tuning.block_time = tuning.step_time = Fixed();
    for (const SimInput tap : {Guard(), Guard(0, 127)}) {
        SimInput without = tap;
        without.buttons = 0;
        SimState with = Run(Coming(5), {SimInput{}, tap}, 40, tuning);
        with.wrestlers[1].guard_held = 0;
        CHECK_EQ(HashState(with), HashState(Run(Coming(5), {SimInput{}, without}, 40, tuning)));
    }
}

TEST(Guard, AMatchFullOfGuardsIsTheSameEverywhere) {
    SimState state = StartState(4);
    for (std::uint32_t tick = 0; tick < 600; ++tick) {
        state = Step(state, GuardedInputs(tick), {});
    }
    CHECK_EQ(HashState(state), kGuardedMatchHash);
}
