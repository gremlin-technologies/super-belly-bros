#include "Match.h"
#include "Test.h"
#include "sumo/KnownHashes.h"

using namespace sumo;

namespace {

constexpr int kFullCharge = 42;  // 0.7 seconds
constexpr int kLaunch = 16;      // 0.27 seconds

// Red holds the button this long with the stick at rest, then lets go with this stick.
SimState LetGo(int held, const SimInput& stick, const SimTuning& tuning,
               std::vector<SimEvent>* seen = nullptr) {
    return Run(Run(StartState(), {Stick(0, 0, true), {}}, held, tuning, seen), {stick, {}}, 1, tuning, seen);
}

Fixed LaunchSpeed(int held) { return Speed(LetGo(held, Stick(0, 127), OpenGround()).wrestlers[0]); }

SimInput StickAlong(Vec2 way, bool belly = false) {
    return Stick(way.x.Raw() / Fixed::kOneRaw, way.y.Raw() / Fixed::kOneRaw, belly);
}

}  // namespace

TEST(Launch, ALongerHoldLaunchesFasterUntilFull) {
    const SimTuning tuning;
    CHECK(Abs(LaunchSpeed(1) - tuning.launch_tap) < kSmall);
    CHECK(Abs(LaunchSpeed(kFullCharge) - tuning.launch_full) < kSmall);
    for (int held = 1; held < kFullCharge; ++held) {
        CHECK(LaunchSpeed(held) < LaunchSpeed(held + 1));
    }
    const Fixed middle = (tuning.launch_tap + tuning.launch_full) / Fixed::FromInt(2);
    CHECK(Abs(LaunchSpeed(kFullCharge / 2) - middle) < Fixed::FromRatio(1, 10));
    CHECK_EQ(LaunchSpeed(10 * kFullCharge), LaunchSpeed(kFullCharge));
}

TEST(Launch, ChargingSlowsWalking) {
    const SimTuning tuning = OpenGround();
    const SimState state = Run(StartState(), {Stick(0, 127, true), {}}, 200, tuning);
    CHECK(Abs(Speed(state.wrestlers[0]) - tuning.walk_speed * tuning.charge_walk) < kSmall);
}

// How far a full charge that misses goes, worked out from the tuning by hand.
TEST(Launch, AMissCarriesYouAsFarAsTheTuningSays) {
    const SimTuning tuning = OpenGround();
    const auto number = [](Fixed value) { return value.Raw() / 65536.0; };
    double speed = number(tuning.launch_full);
    double distance = 0.0;
    for (int tick = 0; tick < kLaunch + 15; ++tick) {
        distance += speed / 60.0;
        const double drag = number(tick < kLaunch - 1 ? tuning.launch_drag : tuning.skid_drag);
        speed = speed > drag / 60.0 ? speed - drag / 60.0 : 0.0;
    }
    const SimState landed = Run(LetGo(kFullCharge, Stick(0, -127), tuning), {}, kLaunch + 14, tuning);
    const double went = -number(landed.wrestlers[0].position.y);
    CHECK(went > distance - 0.01 && went < distance + 0.01);
    // Far enough to be a risk: from the middle, most of the way to the rope.
    CHECK(went > 3.0);
}

TEST(Launch, NoControlUntilTheMissIsOver) {
    const SimTuning tuning = OpenGround();
    const SimState launched = LetGo(kFullCharge, Stick(0, 127), tuning);
    const int busy = kLaunch - 1 + 15;
    CHECK_EQ(HashState(Run(launched, {Stick(127, 0, true), {}}, busy, tuning)),
             HashState(Run(launched, {}, busy, tuning)));
    CHECK(HashState(Run(launched, {Stick(127, 0), {}}, busy + 1, tuning)) !=
          HashState(Run(launched, {}, busy + 1, tuning)));
}

TEST(Launch, WithoutAStickItGoesAtTheOtherWrestler) {
    SimState state = StartState();
    state.wrestlers[1].position = {Fixed::FromInt(1), Fixed::FromInt(3)};
    state = Run(state, {Stick(0, 0, true), {}}, 5);
    const Vec2 to_other = state.wrestlers[1].position - state.wrestlers[0].position;
    state = Run(state, {}, 1);
    const Vec2 went = Normalized(state.wrestlers[0].velocity);
    CHECK(Length(went - Normalized(to_other)) < kSmall);
}

TEST(Launch, AimHelpBendsALaunchThatIsAlmostOnTarget) {
    // Blue is straight to the right. 27 degrees is just wider than 0.5 to the side per meter.
    const auto aside = [](int x, int y) {
        const SimState state = LetGo(5, Stick(x, y), OpenGround());
        const Vec2 stick = Normalized({Fixed::FromInt(x), Fixed::FromInt(y)});
        return Length(Normalized(state.wrestlers[0].velocity) - stick);
    };
    CHECK(aside(127, 0) < kSmall);
    CHECK(aside(110, 40) > Fixed::FromRatio(1, 10));
    CHECK(aside(110, -40) > Fixed::FromRatio(1, 10));
    CHECK(aside(100, 60) < kSmall);
    CHECK(aside(-127, 0) < kSmall);
    CHECK(aside(0, 127) < kSmall);
}

TEST(Launch, TellsWhatHappened) {
    std::vector<SimEvent> seen;
    const SimTuning tuning = OpenGround();
    const SimState state = LetGo(kFullCharge + 20, Stick(0, 127), tuning, &seen);
    Run(state, {}, 60, tuning, &seen);
    CHECK_EQ(seen.size(), std::size_t{3});
    CHECK(seen[0].type == SimEvent::Type::kChargeStarted);
    CHECK(seen[1].type == SimEvent::Type::kLaunched);
    CHECK_EQ(seen[1].strength, Fixed::FromInt(1));
    CHECK(seen[1].direction.y > Fixed::FromRatio(99, 100));
    CHECK(seen[2].type == SimEvent::Type::kMissed);
    CHECK_EQ(static_cast<int>(seen[2].player), 0);
}

TEST(Launch, ListeningChangesNothing) {
    SimState heard = StartState();
    SimState alone = StartState();
    for (std::uint32_t tick = 0; tick < 600; ++tick) {
        EventList events;
        heard = Step(heard, ScriptedInputs(tick), {}, &events);
        alone = Step(alone, ScriptedInputs(tick), {});
    }
    CHECK_EQ(HashState(heard), HashState(alone));
}

// Blue creeps after red with a full charge and lets go as soon as a launch could reach. Red
// only walks around, and blue never gets a belly on them.
TEST(Launch, WalkingAroundBeatsHoldingForever) {
    const Fixed reach = Fixed::FromRatio(15, 10);
    SimState state = StartState();
    Fixed closest = Fixed::FromInt(100);
    int launches = 0;
    for (int tick = 0; tick < 3600; ++tick) {
        const Vec2 apart = state.wrestlers[0].position - state.wrestlers[1].position;
        const Vec2 away = Normalized(apart);
        // Red circles at four and a half meters, about as far as a launch and its skid reach.
        const Fixed out = Clamp((Fixed::FromRatio(45, 10) - Length(apart)) * Fixed::FromInt(2), -Fixed::FromInt(1),
                                Fixed::FromInt(1));
        const Vec2 go = Normalized(Vec2{-away.y, away.x} + away * out) * Fixed::FromInt(127);
        const bool full = ChargeShare(state.wrestlers[1], {}) == Fixed::FromInt(1);
        const bool let_go = full && Length(apart) < Fixed::FromRatio(46, 10);
        launches += let_go ? 1 : 0;
        const Vec2 chase = away * Fixed::FromInt(127);
        state = Step(state, {StickAlong(go), StickAlong(chase, !let_go)}, OpenGround());
        closest = Min(closest, Length(state.wrestlers[0].position - state.wrestlers[1].position));
    }
    CHECK(launches > 10);
    CHECK(closest > reach);
}
