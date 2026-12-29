#include "Match.h"
#include "Test.h"
#include "sumo/KnownHashes.h"

using namespace sumo;

namespace {

constexpr Fixed kReach = Fixed::FromRatio(15, 10);  // Two bellies

struct Met {
    SimState after;
    bool hit = false;
    SimEvent event;
    int perfect_by = -1;
};

// One tick for two wrestlers whose bellies are a hair apart on the x axis. launch is how
// many ticks ago each one launched, or 0.
Met Meet(Fixed left_speed, std::uint32_t left_launch, Fixed right_speed, std::uint32_t right_launch,
         const SimTuning& tuning = OpenGround(), Fixed damage = {}) {
    SimState state;
    const Fixed half = (kReach + Fixed::FromRatio(1, 1000)) / Fixed::FromInt(2);
    state.wrestlers[0].position.x = -half;
    state.wrestlers[1].position.x = half;
    state.wrestlers[0].velocity.x = left_speed;
    state.wrestlers[1].velocity.x = -right_speed;
    state.wrestlers[0].launch = left_launch;
    state.wrestlers[1].launch = right_launch;
    for (Wrestler& wrestler : state.wrestlers) {
        wrestler.damage = damage;
    }
    Met met;
    EventList events;
    met.after = Step(state, {}, tuning, &events);
    for (const SimEvent& event : events) {
        if (event.type == SimEvent::Type::kBellyHit) {
            met.hit = true;
            met.event = event;
        } else if (event.type == SimEvent::Type::kPerfectBump) {
            met.perfect_by = event.player;
        }
    }
    return met;
}

// How far each one flies from there until both have stopped.
Fixed Flight(const Met& met, std::size_t player) {
    const SimState rest = Run(met.after, {}, 300, OpenGround());
    return Length(rest.wrestlers[player].position - met.after.wrestlers[player].position);
}

const Fixed kFull = SimTuning().launch_full;

SimState Swapped(SimState state) {
    std::swap(state.wrestlers[0], state.wrestlers[1]);
    for (Wrestler& wrestler : state.wrestlers) {
        wrestler.hit_by = wrestler.hit_by == 0 ? 0 : 3 - wrestler.hit_by;
    }
    return state;
}

// Turns the ring half around.
SimState Turned(SimState state) {
    for (Wrestler& wrestler : state.wrestlers) {
        wrestler.position = -wrestler.position;
        wrestler.velocity = -wrestler.velocity;
    }
    return state;
}

}  // namespace

TEST(Hit, SwappingThePlayersSwapsTheResult) {
    SimState straight;
    SimState swapped;
    SimState turned;
    int hits = 0;
    for (std::uint32_t tick = 0; tick < 20000; ++tick) {
        const SimInputs inputs = ScriptedInputs(tick);
        // Back to the marks now and then, or both end up apart on the rope.
        if (tick % 600 == 0) {
            straight = StartState();
            swapped = Swapped(straight);
            turned = Turned(straight);
        }
        EventList events;
        straight = Step(straight, inputs, {}, &events);
        swapped = Step(swapped, {inputs[1], inputs[0]}, {});
        const auto turn = [](SimInput input) { return Stick(-input.move_x, -input.move_y, input.buttons != 0); };
        turned = Step(turned, {turn(inputs[0]), turn(inputs[1])}, {});
        for (const SimEvent& event : events) {
            hits += event.type == SimEvent::Type::kBellyHit ? 1 : 0;
            if (event.type == SimEvent::Type::kRoundStarted) {
                // A new round puts everyone on their own mark again.
                swapped = Swapped(straight);
                turned = Turned(straight);
            }
        }
        if (HashState(Swapped(swapped)) != HashState(straight) || HashState(Turned(turned)) != HashState(straight)) {
            CHECK_EQ(tick, 0U);
            break;
        }
    }
    CHECK(hits > 50);
}

TEST(Hit, EqualLaunchesPushBothBackEqually) {
    const Met met = Meet(kFull, 9, kFull, 9);
    CHECK(met.hit);
    CHECK_EQ(met.after.wrestlers[0].velocity.x, -met.after.wrestlers[1].velocity.x);
    CHECK(met.after.wrestlers[0].velocity.x < -Fixed::FromInt(5));
    CHECK(met.event.strength > Fixed::FromRatio(19, 10));
}

TEST(Hit, WhoeverDroveItKeepsMoreGround) {
    const Met met = Meet(kFull, 9, Fixed(), 0);
    CHECK(met.hit);
    CHECK_EQ(static_cast<int>(met.event.player), 0);
    CHECK(met.event.direction.x > Fixed::FromRatio(99, 100));
    CHECK(Abs(met.event.strength - Fixed::FromInt(1)) < Fixed::FromRatio(2, 100));
    CHECK(Flight(met, 1) > Flight(met, 0) * Fixed::FromInt(5));
}

TEST(Hit, MoreClosingSpeedNeverGivesAShorterLaunch) {
    for (const std::uint32_t launch : {0U, 9U}) {
        Fixed last[2];
        for (int tenths = 18; tenths <= 200; ++tenths) {
            const Met met = Meet(Fixed::FromRatio(tenths, 10), launch, Fixed(), 0);
            CHECK(met.hit);
            for (std::size_t player = 0; player < 2; ++player) {
                const Fixed speed = Speed(met.after.wrestlers[player]);
                CHECK(speed >= last[player]);
                last[player] = speed;
            }
        }
    }
}

TEST(Hit, AWalkIntoSomeoneIsOnlyALightBump) {
    const Fixed walk = SimTuning().walk_speed;
    CHECK(Flight(Meet(walk, 0, Fixed(), 0), 1) * Fixed::FromInt(4) < Flight(Meet(kFull, 9, Fixed(), 0), 1));
    // Even at the same speed.
    CHECK(Flight(Meet(kFull, 0, Fixed(), 0), 1) < Flight(Meet(kFull, 9, Fixed(), 0), 1));
}

TEST(Hit, DamageSendsYouFurtherAndNeverFades) {
    const Fixed half = Fixed::FromRatio(1, 2);
    const Met fresh = Meet(kFull, 9, Fixed(), 0);
    const Fixed knock = Speed(fresh.after.wrestlers[1]);
    for (const Fixed damage : {half, Fixed::FromInt(1)}) {
        const Met beaten = Meet(kFull, 9, Fixed(), 0, OpenGround(), damage);
        CHECK(Abs(Speed(beaten.after.wrestlers[1]) - knock * (Fixed::FromInt(1) + damage)) < Fixed::FromRatio(1, 10));
        // The next hit adds what it would add to anyone.
        const Fixed added = Damage(beaten.after.wrestlers[1]) - damage;
        CHECK(Abs(added - Damage(fresh.after.wrestlers[1])) < kSmall);
        const SimState later = Run(beaten.after, {}, 60 * 60, OpenGround());
        CHECK_EQ(Damage(later.wrestlers[1]), Damage(beaten.after.wrestlers[1]));
    }
    CHECK(Abs(Damage(fresh.after.wrestlers[1]) - knock * SimTuning().damage_gain) < kSmall);
}

TEST(Hit, HarderHitsDoMoreDamage) {
    const Fixed walk = Damage(Meet(SimTuning().walk_speed, 0, Fixed(), 0).after.wrestlers[1]);
    const Fixed tap = Damage(Meet(SimTuning().launch_tap, 9, Fixed(), 0).after.wrestlers[1]);
    const Fixed full = Damage(Meet(kFull, 9, Fixed(), 0).after.wrestlers[1]);
    CHECK(walk > Fixed());
    CHECK(tap > walk);
    CHECK(full > tap * Fixed::FromRatio(15, 10));
}

TEST(Hit, ACleanHitCostsNothingAndAClashHurtsBoth) {
    CHECK_EQ(Damage(Meet(kFull, 9, Fixed(), 0).after.wrestlers[0]), Fixed());
    CHECK_EQ(Damage(Meet(kFull, 9, SimTuning().launch_tap, 9).after.wrestlers[0]), Fixed());
    const Met clash = Meet(kFull, 9, kFull, 9);
    CHECK(Damage(clash.after.wrestlers[0]) > Fixed());
    CHECK_EQ(Damage(clash.after.wrestlers[0]), Damage(clash.after.wrestlers[1]));
    // Blue lets go at the last moment, and red gets all of it.
    const Met bump = Meet(kFull, 9, SimTuning().launch_tap, 2);
    CHECK_EQ(bump.perfect_by, 1);
    CHECK_EQ(Damage(bump.after.wrestlers[1]), Fixed());
    CHECK(Damage(bump.after.wrestlers[0]) > Fixed());
}

TEST(Hit, DamageStopsAtItsMostAndCanBeOff) {
    SimTuning tuning = OpenGround();
    tuning.damage_gain = Fixed::FromInt(1);
    CHECK_EQ(Damage(Meet(kFull, 9, Fixed(), 0, tuning).after.wrestlers[1]), tuning.damage_most);
    tuning.damage_gain = Fixed();
    CHECK_EQ(Damage(Meet(kFull, 9, Fixed(), 0, tuning).after.wrestlers[1]), Fixed());
}

TEST(Hit, BothFreezeForLongerAfterABiggerHit) {
    const Met light = Meet(Fixed::FromInt(2), 0, Fixed(), 0);
    const Met full = Meet(kFull, 9, Fixed(), 0);
    CHECK(light.after.wrestlers[0].pause >= 3 && light.after.wrestlers[0].pause <= 4);
    CHECK_EQ(full.after.wrestlers[1].pause, 11U);
    CHECK_EQ(Meet(kFull, 9, kFull, 9).after.wrestlers[0].pause, 11U);

    // Frozen means nothing but the clock changes, whatever anyone presses.
    SimState state = full.after;
    for (std::uint32_t left = 11; left > 0; --left) {
        const SimState before = state;
        state = Step(state, {Stick(127, 0, true), Stick(0, 127, true)}, OpenGround());
        CHECK_EQ(state.wrestlers[0].pause, left - 1);
        CHECK_EQ(state.wrestlers[1].pause, left - 1);
        CHECK(state.wrestlers[1].position == before.wrestlers[1].position);
        CHECK(state.wrestlers[1].velocity == before.wrestlers[1].velocity);
        CHECK_EQ(state.wrestlers[1].recover, before.wrestlers[1].recover);
    }
    state = Step(state, {}, OpenGround());
    CHECK(state.wrestlers[1].position.x > full.after.wrestlers[1].position.x);
}

TEST(Hit, TheOneWhoGotHitHasNoControlForAWhile) {
    const Met met = Meet(kFull, 9, Fixed(), 0);
    const std::uint32_t helpless = met.after.wrestlers[1].recover - 1;
    CHECK(helpless > 15 && helpless < 40);
    const int until = static_cast<int>(met.after.wrestlers[0].pause + helpless);
    CHECK(Run(met.after, {Stick(0, 0), Stick(0, 127, true)}, until, OpenGround()).wrestlers[1].position ==
          Run(met.after, {}, until, OpenGround()).wrestlers[1].position);
    CHECK(Run(met.after, {Stick(0, 0), Stick(0, 127)}, until + 2, OpenGround()).wrestlers[1].position.y > Fixed());
}

TEST(Hit, AHitEndsACharge) {
    SimState state = StartState();
    state = Run(state, {Stick(0, 0), Stick(0, 0, true)}, 30);
    state.wrestlers[0].position.x = state.wrestlers[1].position.x - kReach - kSmall;
    state.wrestlers[0].velocity.x = Fixed::FromInt(5);
    state.wrestlers[0].launch = 3;
    state = Run(state, {Stick(0, 0), Stick(0, 0, true)}, 1);
    CHECK(state.wrestlers[0].pause > 0);
    CHECK_EQ(state.wrestlers[1].charge, 0U);
}

TEST(Hit, APerfectBumpWorksForItsWholeWindowAndNoLonger) {
    const Fixed tap = SimTuning().launch_tap;
    // Step counts the launch up by one before the bellies meet. Meeting on the very tick of
    // letting go can't be set up this way, so that one goes through the button.
    for (std::uint32_t age = 2; age <= 8; ++age) {
        const Met met = Meet(kFull, 9, tap, age - 1);
        CHECK(met.hit);
        CHECK_EQ(met.perfect_by, age <= 5 ? 1 : -1);
        const bool sent_back = Speed(met.after.wrestlers[0]) > Speed(met.after.wrestlers[1]);
        CHECK_EQ(sent_back, age <= 5);
    }
}

TEST(Hit, APerfectBumpWorksOnTheTickOfLettingGo) {
    SimState state;
    state.wrestlers[0].position.x = -kReach / Fixed::FromInt(2);
    state.wrestlers[1].position.x = kReach / Fixed::FromInt(2) + kSmall;
    state.wrestlers[0].velocity.x = kFull;
    state.wrestlers[0].launch = 9;
    state.wrestlers[1].charge = 5;
    std::vector<SimEvent> seen;
    state = Run(state, {}, 1, OpenGround(), &seen);
    CHECK_EQ(seen.size(), std::size_t{3});
    CHECK(seen[1].type == SimEvent::Type::kPerfectBump);
    CHECK_EQ(static_cast<int>(seen[1].player), 1);
}

// The same through the buttons: red's full launch is on its way, and blue lets go this many
// ticks before the bellies meet.
TEST(Hit, APerfectBumpComesFromLettingGoLate) {
    const auto bumped = [](int let_go) {
        SimState state = StartState();
        state.wrestlers[0].position.x = -Fixed::FromInt(2);
        state.wrestlers[1].position.x = Fixed::FromInt(2);
        state = Run(state, {Stick(0, 0, true), {}}, 42);
        std::vector<SimEvent> seen;
        for (int tick = 0; tick < 30; ++tick) {
            state = Run(state, {Stick(0, 0), Stick(0, 0, tick >= let_go - 10 && tick < let_go)}, 1, {}, &seen);
        }
        for (const SimEvent& event : seen) {
            if (event.type == SimEvent::Type::kPerfectBump) {
                return static_cast<int>(event.player);
            }
        }
        return -1;
    };
    // Red covers the gap in 16 ticks or so, a little less when blue comes along.
    CHECK_EQ(bumped(2), -1);
    CHECK_EQ(bumped(5), -1);
    CHECK_EQ(bumped(11), 1);
    CHECK_EQ(bumped(13), 1);
    CHECK_EQ(bumped(25), -1);
}

TEST(Hit, TwoFreshLaunchesAreJustAClash) {
    CHECK_EQ(Meet(kFull, 2, kFull, 2).perfect_by, -1);
    CHECK_EQ(Meet(kFull, 9, kFull, 9).perfect_by, -1);
    CHECK_EQ(Meet(kFull, 2, Fixed(), 0).perfect_by, -1);
}

TEST(Hit, NobodyFliesThroughAnyone) {
    SimTuning tuning = OpenGround();
    for (int speed = 5; speed <= 30; ++speed) {
        tuning.launch_full = Fixed::FromInt(speed);
        for (int gap = 0; gap < 40; ++gap) {
            SimState state = StartState();
            state.wrestlers[0].position.x = state.wrestlers[1].position.x - kReach - Fixed::FromRatio(gap, 40);
            state = Run(state, {Stick(0, 0, true), Stick(0, 0, true)}, 42, tuning);
            bool hit = false;
            for (int tick = 0; tick < 40; ++tick) {
                EventList events;
                state = Step(state, {}, tuning, &events);
                for (const SimEvent& event : events) {
                    hit = hit || event.type == SimEvent::Type::kBellyHit;
                }
                CHECK(state.wrestlers[0].position.x < state.wrestlers[1].position.x);
            }
            CHECK(hit);
        }
    }
}

TEST(Hit, PressedBelliesStayTogetherQuietly) {
    SimState state;
    state.wrestlers[0].position.x = -kReach / Fixed::FromInt(2);
    state.wrestlers[1].position.x = kReach / Fixed::FromInt(2);
    std::vector<SimEvent> seen;
    // Red pushes harder, so the pair drifts right, belly to belly.
    Fixed last = state.wrestlers[0].position.x;
    for (int tick = 0; tick < 300; ++tick) {
        state = Run(state, {Stick(127, 0), Stick(-60, 0)}, 1, OpenGround(), &seen);
        CHECK(Abs(state.wrestlers[1].position.x - state.wrestlers[0].position.x - kReach) < kSmall);
        CHECK(state.wrestlers[0].position.x >= last);
        last = state.wrestlers[0].position.x;
    }
    CHECK(seen.empty());
    CHECK(last > Fixed::FromInt(1));
}

TEST(Hit, MiddlesThatAlmostTouchStillGetAClearDirection) {
    const auto meet = [](Vec2 between, Vec2 speed) {
        SimState state;
        state.wrestlers[1].position = between;
        state.wrestlers[0].velocity = speed;
        state.wrestlers[0].launch = 9;
        return Step(state, {}, OpenGround()).wrestlers[1];
    };
    // Only steps apart, sideways to how red moves: the hit goes the way red moves.
    const Wrestler hit = meet({Fixed::FromRaw(10900), Fixed::FromRaw(3)}, {Fixed::FromInt(10), Fixed()});
    CHECK(hit.velocity.x > Fixed::FromInt(5));
    CHECK(Abs(hit.velocity.y) < Fixed::FromRatio(1, 10));
    // On the same spot and standing still, they still come apart.
    const Wrestler apart = meet({}, {});
    CHECK(Abs(Length(apart.position) - kReach / Fixed::FromInt(2)) < kSmall);
}

TEST(Hit, OddTuningDoesntBreakTheMath) {
    SimTuning tuning;
    VisitTuning(tuning, [](const char*, Fixed& value) { value = Fixed::Max(); });
    SimTuning zero;
    VisitTuning(zero, [](const char*, Fixed& value) { value = Fixed(); });
    SimState large = StartState();
    SimState none = StartState();
    for (std::uint32_t tick = 0; tick < 2000; ++tick) {
        large = Step(large, ScriptedInputs(tick), tuning);
        none = Step(none, ScriptedInputs(tick), zero);
    }
    CHECK_EQ(large.tick, 2000U);
    CHECK_EQ(none.tick, 2000U);
}
