// The values that only change what a match looks and sounds like. The game reads them from
// Tuning/show.json, and nothing in the match can depend on them.
#pragma once

#include "sumo/Fixed.h"

namespace sumo {

// The file says what each one does. They start at 0, which is no show at all.
struct ShowTuning {
    Fixed show;
    Fixed squash;
    Fixed spring;
    Fixed damping;
    Fixed swell;
    Fixed jiggle;
    Fixed waddle;
    Fixed lean;
    Fixed hop;
    Fixed flash;
    Fixed zoom;
    Fixed shake;
    Fixed shake_time;
    Fixed dust;
    Fixed volume;
    Fixed pitch;
    Fixed boing;
};

template <typename Tuning, typename Visitor>
constexpr auto VisitTuning(Tuning& tuning, Visitor&& visit) -> decltype(tuning.show, void()) {
    visit("show", tuning.show);
    visit("squash", tuning.squash);
    visit("spring", tuning.spring);
    visit("damping", tuning.damping);
    visit("swell", tuning.swell);
    visit("jiggle", tuning.jiggle);
    visit("waddle", tuning.waddle);
    visit("lean", tuning.lean);
    visit("hop", tuning.hop);
    visit("flash", tuning.flash);
    visit("zoom", tuning.zoom);
    visit("shake", tuning.shake);
    visit("shake_time", tuning.shake_time);
    visit("dust", tuning.dust);
    visit("volume", tuning.volume);
    visit("pitch", tuning.pitch);
    visit("boing", tuning.boing);
}

}  // namespace sumo
