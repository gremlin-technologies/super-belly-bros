// Everything around the matches: who has joined, when a match starts, and the pause menu. Plain
// logic without a screen. The game tells it what people press, does what it answers, and shows
// what it says.
#pragma once

#include <cstdint>

#include "sumo/Seats.h"
#include "sumo/TickClock.h"

namespace sumo {

class Session {
public:
    enum class Stage : std::uint8_t {
        // The title, and people joining. Whoever has joined can already bump around.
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
    enum class Choice : std::uint8_t { kResume, kRestart, kTitle, kQuit };
    static constexpr int kChoices = 4;

    // From the last one joining to the first countdown. Once four are in, nobody else can come.
    static constexpr std::uint32_t kTicksToStart = 4 * kTicksPerSecond;
    static constexpr std::uint32_t kTicksToStartFull = 3 * kTicksPerSecond / 2;

    // The belly button went down on a device.
    Action PressBelly(std::int32_t device) {
        if (stage_ == Stage::kPaused) {
            return Choose();
        }
        const std::uint32_t before = seats_.Count();
        seats_.Join(device);
        if (stage_ == Stage::kMatch || seats_.Count() == before) {
            // Someone who joins during a match waits for the next one.
            return Action::kNone;
        }
        return GatherAgain();
    }

    // The menu button went down: leaves the seat before a match, and pauses during one.
    Action PressMenu(std::int32_t device) {
        switch (stage_) {
        case Stage::kJoin:
            if (seats_.SeatOf(device) == Seats::kSeats) {
                return Action::kNone;
            }
            seats_.Leave(device);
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
            choice_ = ((choice_ + by) % kChoices + kChoices) % kChoices;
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
        if (seat >= playing_) {
            // They were only waiting for the next match.
            seats_.Leave(device);
            return Action::kNone;
        }
        // During a match the seat stays theirs, and everyone waits.
        seats_.Unplug(device);
        return Action::kNone;
    }
    void PlugIn(std::int32_t device) { seats_.PlugIn(device); }

    // Time passes. match is how the match stands now.
    Action Advance(std::int64_t nanoseconds, const SimState& match) {
        clock_.Add(nanoseconds);
        Action action = Action::kNone;
        while (clock_.HasTick()) {
            clock_.TakeTick();
            if (starts_in_ > 0 && --starts_in_ == 0) {
                action = StartMatch();
            }
        }
        const bool over = match.won_by > 0 && match.reset == 0;
        if (action == Action::kNone && stage_ == Stage::kMatch && over && seats_.Count() > playing_) {
            // Someone new is waiting, so everyone gathers again instead of a rematch.
            action = GatherAgain();
        }
        return action;
    }

    // Straight into a match, for automatic checks.
    void SkipJoining() {
        StartMatch();
        starts_in_ = 0;
    }

    Stage GetStage() const { return stage_; }
    Choice GetChoice() const { return static_cast<Choice>(choice_); }
    const Seats& GetSeats() const { return seats_; }
    std::uint32_t Playing() const { return playing_; }
    // Ticks until the match starts by itself, or 0 while it needs more people.
    std::uint32_t StartsIn() const { return starts_in_; }
    // Nothing moves during a pause, or while someone's controller is unplugged.
    bool IsHeld() const { return stage_ == Stage::kPaused || seats_.AnyoneUnplugged(); }

private:
    Action Choose() {
        switch (GetChoice()) {
        case Choice::kResume:
            stage_ = Stage::kMatch;
            return Action::kNone;
        case Choice::kRestart:
            return StartMatch();
        case Choice::kTitle:
            seats_ = Seats();
            return GatherAgain();
        case Choice::kQuit:
            return Action::kQuit;
        }
        return Action::kNone;
    }

    Action StartMatch() {
        stage_ = Stage::kMatch;
        playing_ = seats_.Count();
        return Action::kStartMatch;
    }

    Action GatherAgain() {
        stage_ = Stage::kJoin;
        clock_ = TickClock();
        const std::uint32_t here = seats_.Count();
        starts_in_ = here < 2 ? 0 : (seats_.IsFull() ? kTicksToStartFull : kTicksToStart);
        return Action::kWarmUp;
    }

    Seats seats_;
    Stage stage_ = Stage::kJoin;
    TickClock clock_;
    std::uint32_t starts_in_ = 0;
    // How many are in the match that is on. Whoever joined later has a higher seat.
    std::uint32_t playing_ = 0;
    int choice_ = 0;
};

}  // namespace sumo
