// Everything around the matches: who has joined, who is still dressing, when a match starts, and the
// pause menu. Plain logic without a screen. The game tells it what people press, does what it answers, and shows
// what it says.
#pragma once

#include <cstdint>

#include "sumo/Seats.h"
#include "sumo/TickClock.h"

namespace sumo {

class Session {
public:
    enum class Stage : std::uint8_t {
        // The title, and people joining. Everyone who joins dresses their wrestler first. Once all
        // of them are ready, they can bump around until the match starts.
        kJoin,
        kMatch,
        kPaused,
    };
    // What the game has to do now.
    enum class Action : std::uint8_t {
        kNone,
        // Everyone on their marks for bumping around, without a score.
        kWarmUp,
        kStartMatch,
        kQuit,
    };
    enum class Choice : std::uint8_t {
        kResume,
        // Only there while someone is unplugged: they went home, and the rest go on.
        kWithout,
        kRestart,
        // Everyone who is still there dresses again, and then a new match starts.
        kDress,
        kTitle,
        kQuit,
    };
    static constexpr int kMostChoices = 6;

    // From the last one getting ready to the first countdown. Once four are in, nobody else can come.
    static constexpr std::uint32_t kTicksToStart = 4 * kTicksPerSecond;
    static constexpr std::uint32_t kTicksToStartFull = 3 * kTicksPerSecond / 2;

    // The belly button went down on a device. match is how the match stands now.
    Action PressBelly(std::int32_t device, const SimState& match) {
        if (stage_ == Stage::kPaused) {
            return Choose();
        }
        const std::size_t seat = seats_.SeatOf(device);
        if (stage_ == Stage::kJoin && seat < Seats::kSeats) {
            if (seats_.IsReady(seat)) {
                return Action::kNone;
            }
            seats_.SetReady(seat, true);
            return seats_.AllReady() ? GatherAgain() : Action::kNone;
        }
        const bool over = match.won_by > 0 && match.reset == 0;
        if (stage_ == Stage::kMatch && !over && !seats_.AnyoneUnplugged()) {
            // Nobody gets into the middle of a match, least of all by leaning on the keyboard.
            return Action::kNone;
        }
        const std::uint32_t before = seats_.Count();
        seats_.Join(device);
        // Someone new before a match or after one: everyone gathers in the ring again.
        return seats_.Count() > before ? GatherAgain() : Action::kNone;
    }

    // The menu button went down. Before a match someone who is ready goes back to dressing, and
    // someone who is dressing leaves their seat. During one it pauses.
    Action PressMenu(std::int32_t device) {
        switch (stage_) {
        case Stage::kJoin:
            if (seats_.SeatOf(device) == Seats::kSeats) {
                return Action::kNone;
            }
            if (seats_.IsReady(seats_.SeatOf(device))) {
                seats_.SetReady(seats_.SeatOf(device), false);
            } else {
                seats_.Leave(device);
            }
            return GatherAgain();
        case Stage::kMatch:
            stage_ = Stage::kPaused;
            choice_ = 0;
            return Action::kNone;
        case Stage::kPaused:
            stage_ = Stage::kMatch;
            return Action::kNone;
        }
        return Action::kNone;
    }

    // Down the pause menu for 1, up for -1.
    void Move(int by) {
        if (stage_ == Stage::kPaused) {
            choice_ = ((choice_ + by) % Choices() + Choices()) % Choices();
        }
    }

    Action Unplug(std::int32_t device) {
        const std::size_t seat = seats_.SeatOf(device);
        if (seat == Seats::kSeats) {
            return Action::kNone;
        }
        if (stage_ == Stage::kJoin) {
            seats_.Leave(device);
            return GatherAgain();
        }
        // During a match the seat stays theirs, and everyone waits.
        const Choice before = GetChoice();
        seats_.Unplug(device);
        KeepChoice(before);
        return Action::kNone;
    }
    void PlugIn(std::int32_t device) {
        const Choice before = GetChoice();
        seats_.PlugIn(device);
        KeepChoice(before);
    }

    // Time passes.
    Action Advance(std::int64_t nanoseconds) {
        clock_.Add(nanoseconds);
        Action action = Action::kNone;
        while (clock_.HasTick()) {
            clock_.TakeTick();
            if (starts_in_ > 0 && --starts_in_ == 0) {
                action = StartMatch();
            }
        }
        return action;
    }

    // Straight into a match, for automatic checks.
    void SkipJoining() {
        StartMatch();
        starts_in_ = 0;
    }

    Stage GetStage() const { return stage_; }
    // The pause menu, from the top.
    int Choices() const { return seats_.AnyoneUnplugged() ? kMostChoices : kMostChoices - 1; }
    Choice ChoiceAt(int line) const {
        return static_cast<Choice>(line > 0 && !seats_.AnyoneUnplugged() ? line + 1 : line);
    }
    int ChosenLine() const { return choice_; }
    Choice GetChoice() const { return ChoiceAt(choice_); }
    const Seats& GetSeats() const { return seats_; }
    // Someone here is still picking what they wear. Nobody moves until they're done.
    bool IsDressing() const { return stage_ == Stage::kJoin && !seats_.AllReady(); }
    // Ticks until the match starts by itself, or 0 while it needs more people or someone dresses.
    std::uint32_t StartsIn() const { return starts_in_; }
    // Nothing moves during a pause, or while someone's controller is unplugged.
    bool IsHeld() const { return stage_ == Stage::kPaused || seats_.AnyoneUnplugged(); }

private:
    // The menu has one line more or less now. The mark stays on what it was on, or goes to the top.
    void KeepChoice(Choice before) {
        choice_ = 0;
        for (int i = 0; i < Choices(); ++i) {
            choice_ = ChoiceAt(i) == before ? i : choice_;
        }
    }

    Action Choose() {
        switch (GetChoice()) {
        case Choice::kResume:
            stage_ = Stage::kMatch;
            return Action::kNone;
        case Choice::kWithout:
            LeaveUnplugged();
            return seats_.Count() < 2 ? GatherAgain() : StartMatch();
        case Choice::kRestart:
            return StartMatch();
        case Choice::kDress:
            // Nobody can dress someone without a controller, so the rest don't wait for them.
            LeaveUnplugged();
            seats_.SetAllReady(false);
            return GatherAgain();
        case Choice::kTitle:
            seats_ = Seats();
            return GatherAgain();
        case Choice::kQuit:
            return Action::kQuit;
        }
        return Action::kNone;
    }

    void LeaveUnplugged() {
        for (std::size_t i = Seats::kSeats; i-- > 0;) {
            if (seats_.IsUnplugged(i)) {
                seats_.Leave(seats_.DeviceOf(i));
            }
        }
    }

    Action StartMatch() {
        stage_ = Stage::kMatch;
        seats_.SetAllReady(true);
        return Action::kStartMatch;
    }

    Action GatherAgain() {
        stage_ = Stage::kJoin;
        clock_ = TickClock();
        const std::uint32_t here = seats_.Count();
        starts_in_ = here < 2 || !seats_.AllReady() ? 0 : (seats_.IsFull() ? kTicksToStartFull : kTicksToStart);
        return Action::kWarmUp;
    }

    Seats seats_;
    Stage stage_ = Stage::kJoin;
    TickClock clock_;
    std::uint32_t starts_in_ = 0;
    int choice_ = 0;
};

}  // namespace sumo
