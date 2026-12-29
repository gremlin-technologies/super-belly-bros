#include "Test.h"
#include "sumo/Session.h"

using namespace sumo;

namespace {

using Action = Session::Action;
using Stage = Session::Stage;
using Choice = Session::Choice;

constexpr std::int64_t kFrame = 1000000000 / 60 + 1;

// Lets time pass, and returns the last thing the game was told to do.
Action Wait(Session& session, std::uint32_t frames) {
    Action last = Action::kNone;
    for (std::uint32_t i = 0; i < frames; ++i) {
        const Action action = session.Advance(kFrame);
        last = action != Action::kNone ? action : last;
    }
    return last;
}

Session Playing(std::int32_t players) {
    Session session;
    for (std::int32_t device = 1; device <= players; ++device) {
        session.PressBelly(device, StartState());
    }
    CHECK(Wait(session, Session::kTicksToStart) == Action::kStartMatch);
    CHECK(session.GetStage() == Stage::kMatch);
    return session;
}

SimState Over(std::uint32_t players) {
    SimState match = StartState(players);
    match.won_by = 1;
    return match;
}

}  // namespace

TEST(Session, OnePressEachIsEnoughToStart) {
    Session session;
    CHECK(session.GetStage() == Stage::kJoin);
    CHECK(session.PressBelly(5, StartState()) == Action::kWarmUp);
    CHECK(Wait(session, 2000) == Action::kNone);
    CHECK_EQ(session.StartsIn(), 0U);
    CHECK(session.PressBelly(8, StartState()) == Action::kWarmUp);
    CHECK_EQ(session.StartsIn(), Session::kTicksToStart);
    CHECK(Wait(session, Session::kTicksToStart - 1) == Action::kNone);
    CHECK(Wait(session, 1) == Action::kStartMatch);
    CHECK(session.GetStage() == Stage::kMatch);
}

TEST(Session, EveryoneWhoJoinsGetsTheFullWaitAndFourStartSooner) {
    Session session;
    session.PressBelly(1, StartState());
    session.PressBelly(2, StartState());
    Wait(session, 200);
    CHECK(session.PressBelly(3, StartState()) == Action::kWarmUp);
    CHECK_EQ(session.StartsIn(), Session::kTicksToStart);
    // Bumping around while waiting changes nothing.
    Wait(session, 100);
    CHECK(session.PressBelly(1, StartState()) == Action::kNone);
    CHECK_EQ(session.StartsIn(), Session::kTicksToStart - 100);
    session.PressBelly(4, StartState());
    CHECK_EQ(session.StartsIn(), Session::kTicksToStartFull);
    CHECK(session.PressBelly(5, StartState()) == Action::kNone);
    CHECK_EQ(session.GetSeats().Count(), 4U);
}

TEST(Session, LeavingBeforeTheMatchStopsTheClock) {
    Session session;
    session.PressBelly(1, StartState());
    session.PressBelly(2, StartState());
    CHECK(session.PressMenu(9) == Action::kNone);
    CHECK(session.PressMenu(1) == Action::kWarmUp);
    CHECK_EQ(session.GetSeats().DeviceOf(0), 2);
    CHECK_EQ(session.StartsIn(), 0U);
    CHECK(Wait(session, 1000) == Action::kNone);
    // Pulling the plug is leaving too.
    CHECK(session.Unplug(2) == Action::kWarmUp);
    CHECK_EQ(session.GetSeats().Count(), 0U);
    CHECK(!session.IsHeld());
}

TEST(Session, AnyoneCanPauseAndPick) {
    Session session = Playing(2);
    CHECK(session.PressMenu(2) == Action::kNone);
    CHECK(session.GetStage() == Stage::kPaused);
    CHECK(session.IsHeld());
    CHECK(session.GetChoice() == Choice::kResume);
    session.Move(-1);
    CHECK(session.GetChoice() == Choice::kQuit);
    session.Move(1);
    session.Move(1);
    CHECK(session.GetChoice() == Choice::kRestart);
    CHECK(session.PressBelly(1, StartState()) == Action::kStartMatch);
    CHECK(session.GetStage() == Stage::kMatch);

    session.PressMenu(1);
    CHECK(session.GetChoice() == Choice::kResume);
    CHECK(session.PressBelly(2, StartState()) == Action::kNone);
    CHECK(!session.IsHeld());
    // The menu button closes it as well.
    session.PressMenu(1);
    session.PressMenu(2);
    CHECK(session.GetStage() == Stage::kMatch);

    session.PressMenu(1);
    session.Move(3);
    CHECK(session.PressBelly(2, StartState()) == Action::kQuit);
}

TEST(Session, BackToTheTitleEmptiesTheSeats) {
    Session session = Playing(3);
    session.PressMenu(1);
    session.Move(2);
    CHECK(session.PressBelly(3, StartState()) == Action::kWarmUp);
    CHECK(session.GetStage() == Stage::kJoin);
    CHECK_EQ(session.GetSeats().Count(), 0U);
    CHECK_EQ(session.StartsIn(), 0U);
}

TEST(Session, NobodyGetsIntoTheMiddleOfAMatch) {
    Session session = Playing(2);
    CHECK(session.PressBelly(7, StartState()) == Action::kNone);
    SimState match = Over(2);
    match.reset = 5;
    CHECK(session.PressBelly(7, match) == Action::kNone);
    CHECK_EQ(session.GetSeats().Count(), 2U);
    // Once the result is up, someone new is welcome.
    match.reset = 0;
    CHECK(session.PressBelly(1, match) == Action::kNone);
    CHECK(session.PressBelly(7, match) == Action::kWarmUp);
    CHECK(session.GetStage() == Stage::kJoin);
    CHECK(Wait(session, Session::kTicksToStart) == Action::kStartMatch);
    CHECK_EQ(session.GetSeats().Count(), 3U);
}

TEST(Session, AnUnpluggedPlayerStopsTheMatchUntilSomeoneTakesOver) {
    Session session = Playing(2);
    CHECK(session.Unplug(2) == Action::kNone);
    CHECK(session.IsHeld());
    CHECK_EQ(session.GetSeats().Count(), 2U);
    session.PlugIn(2);
    CHECK(!session.IsHeld());
    session.Unplug(2);
    CHECK(session.PressBelly(8, StartState()) == Action::kNone);
    CHECK(!session.IsHeld());
    CHECK_EQ(session.GetSeats().DeviceOf(1), 8);
    CHECK(session.Unplug(99) == Action::kNone);
}

TEST(Session, TheRestCanGoOnWithoutSomeoneWhoLeft) {
    Session session = Playing(3);
    session.PressMenu(1);
    CHECK_EQ(session.Choices(), 4);
    session.Move(1);
    CHECK(session.GetChoice() == Choice::kRestart);
    session.PressMenu(1);

    session.Unplug(2);
    session.PressMenu(1);
    CHECK_EQ(session.Choices(), 5);
    session.Move(1);
    CHECK(session.GetChoice() == Choice::kWithout);
    CHECK(session.PressBelly(3, StartState()) == Action::kStartMatch);
    CHECK_EQ(session.GetSeats().Count(), 2U);
    CHECK_EQ(session.GetSeats().DeviceOf(1), 3);
    CHECK(!session.IsHeld());

    // The last one left goes back to waiting for others.
    session.Unplug(3);
    session.PressMenu(1);
    session.Move(1);
    CHECK(session.PressBelly(1, StartState()) == Action::kWarmUp);
    CHECK(session.GetStage() == Stage::kJoin);
    CHECK_EQ(session.GetSeats().Count(), 1U);
}

TEST(Session, TheMarkStaysOnItsChoiceWhenAControllerGoesOrComesBack) {
    Session session = Playing(2);
    session.PressMenu(1);
    session.Move(2);
    session.Unplug(2);
    CHECK_EQ(session.ChosenLine(), 3);
    CHECK(session.GetChoice() == Choice::kTitle);
    session.PlugIn(2);
    CHECK(session.GetChoice() == Choice::kTitle);
    session.PressMenu(1);
    session.Unplug(2);
    session.PressMenu(1);
    session.Move(1);
    session.PlugIn(2);
    CHECK(session.GetChoice() == Choice::kResume);
}

TEST(Session, AutomaticChecksSkipTheJoining) {
    Session session;
    session.PressBelly(0, StartState());
    session.PressBelly(1, StartState());
    session.SkipJoining();
    CHECK(session.GetStage() == Stage::kMatch);
    CHECK(Wait(session, 1000) == Action::kNone);
}
