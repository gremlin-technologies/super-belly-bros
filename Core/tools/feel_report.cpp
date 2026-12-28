// Plays bot rounds and prints what they look like in numbers. It can catch a change that
// breaks the pace. It can't say whether the game is fun.
//
//   sumo_feel_report <Tuning folder> [rounds] [seed]
//
// Fails when one side of the screen wins more than 55% of the rounds between equal bots.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "Bot.h"
#include "sumo/TuningFile.h"

using namespace sumo;

namespace {

constexpr std::uint32_t kLongestRound = 60 * kTicksPerSecond;

struct Totals {
    std::vector<std::uint32_t> ticks;
    std::array<int, kPlayerCount> wins{};
    int replays = 0;
    int stuck = 0;
    int hits = 0;
    int perfect = 0;
    int launches = 0;
    int misses = 0;
    int teeters = 0;
    int saves = 0;
    int one_hit = 0;
    // Hits at least 0.8 strong, and how far the other one flew before getting control back.
    std::int64_t full_hits = 0;
    std::int64_t full_flight = 0;
    std::int64_t wobble = 0;
};

void PlayRound(const SimTuning& tuning, const std::array<bots::Skill, kPlayerCount>& skills, std::uint64_t seed,
               Totals& totals) {
    std::array<bots::Bot, kPlayerCount> players = {bots::Bot(skills[0], 0, seed), bots::Bot(skills[1], 1, seed)};
    SimState state = StartState();
    int hits = 0;
    std::size_t flying = kPlayerCount;
    Vec2 flew_from;
    const auto land = [&]() {
        if (flying < kPlayerCount) {
            totals.full_flight += Length(state.wrestlers[flying].position - flew_from).Raw();
            totals.full_hits += 1;
            flying = kPlayerCount;
        }
    };
    while (state.reset == 0 && state.tick < kLongestRound) {
        EventList events;
        state = Step(state, {players[0].Press(state, tuning), players[1].Press(state, tuning)}, tuning, &events);
        if (flying < kPlayerCount && (state.wrestlers[flying].recover == 0 || state.reset > 0)) {
            land();
        }
        for (const SimEvent& event : events) {
            switch (event.type) {
            case SimEvent::Type::kBellyHit:
                ++hits;
                land();
                if (event.strength > Fixed::FromRatio(8, 10)) {
                    flying = 1U - event.player;
                    flew_from = state.wrestlers[flying].position;
                }
                break;
            case SimEvent::Type::kPerfectBump: ++totals.perfect; break;
            case SimEvent::Type::kLaunched: ++totals.launches; break;
            case SimEvent::Type::kMissed: ++totals.misses; break;
            case SimEvent::Type::kTeeterStarted: ++totals.teeters; break;
            case SimEvent::Type::kSaved: ++totals.saves; break;
            default: break;
            }
        }
    }
    totals.hits += hits;
    totals.one_hit += hits <= 1 ? 1 : 0;
    totals.ticks.push_back(state.tick);
    totals.wobble += Max(state.wrestlers[0].wobble, state.wrestlers[1].wobble).Raw();
    if (state.reset == 0) {
        ++totals.stuck;
    } else if (state.wrestlers[0].out == state.wrestlers[1].out) {
        ++totals.replays;
    } else {
        ++totals.wins[state.wrestlers[0].out != 0 ? 1 : 0];
    }
}

// value / over with one digit after the point.
std::string Share(std::int64_t value, std::int64_t over) {
    const std::int64_t tenths = over == 0 ? 0 : (value * 20 + over) / (over * 2);
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
}

void Row(const char* what, const std::string& value) { std::printf("| %s | %s |\n", what, value.c_str()); }

Totals Play(const SimTuning& tuning, const bots::Skill& left, const bots::Skill& right, int rounds,
            std::uint64_t seed) {
    Totals totals;
    for (int round = 0; round < rounds; ++round) {
        PlayRound(tuning, {left, right}, seed + static_cast<std::uint64_t>(round), totals);
    }
    std::sort(totals.ticks.begin(), totals.ticks.end());
    return totals;
}

}  // namespace

int main(int count, char** words) {
    if (count < 2) {
        std::fprintf(stderr, "usage: sumo_feel_report <Tuning folder> [rounds] [seed]\n");
        return 2;
    }
    std::ifstream file(std::string(words[1]) + "/default.json", std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    std::vector<TuningEntry> entries;
    SimTuning tuning;
    std::string error;
    if (!file || !ParseTuningFile(text.str(), entries, error) || !ApplyTuning(entries, tuning, error)) {
        std::fprintf(stderr, "Can't use %s/default.json. %s\n", words[1], error.c_str());
        return 1;
    }
    const int rounds = std::max(count > 2 ? std::atoi(words[2]) : 1000, 10);
    const std::uint64_t seed = count > 3 ? std::strtoull(words[3], nullptr, 10) : 1;

    const bots::Skill& middle = bots::kSkills[1];
    const Totals even = Play(tuning, middle, middle, rounds, seed);
    std::int64_t all = 0;
    for (const std::uint32_t ticks : even.ticks) {
        all += ticks;
    }
    const auto at = [&even](std::size_t percent) {
        return Share(even.ticks[(even.ticks.size() - 1) * percent / 100], kTicksPerSecond) + " s";
    };
    std::printf("| %d rounds, equal bots | |\n| --- | --- |\n", rounds);
    Row("Round length, average", Share(all, static_cast<std::int64_t>(rounds) * kTicksPerSecond) + " s");
    Row("Round length, short to long (10%, half, 90%)", at(10) + ", " + at(50) + ", " + at(90));
    Row("Hits per round", Share(even.hits, rounds));
    Row("Rounds over after one hit or none", Share(even.one_hit * 100, rounds) + "%");
    Row("Launches that miss", Share(even.misses * 100, even.launches) + "%");
    Row("Hits that are perfect bumps", Share(even.perfect * 100, even.hits) + "%");
    Row("Flight after a hard hit", Share(even.full_flight, even.full_hits * Fixed::kOneRaw) + " m");
    Row("Wobble at the end of a round", Share(even.wobble, static_cast<std::int64_t>(rounds) * Fixed::kOneRaw));
    Row("Teeters per round", Share(even.teeters, rounds));
    Row("Teeters saved", Share(even.saves * 100, even.teeters) + "%");
    Row("Rounds won from the left", Share(even.wins[0] * 100, even.wins[0] + even.wins[1]) + "%");
    Row("Rounds replayed", Share(even.replays * 100, rounds) + "%");
    Row("Rounds still going after a minute", Share(even.stuck * 100, rounds) + "%");
    for (const std::size_t better : {1U, 2U}) {
        const Totals uneven = Play(tuning, bots::kSkills[better], bots::kSkills[better - 1], rounds, seed);
        const std::string what = std::string("Rounds a bot of level ") + std::to_string(better + 1) +
                                 " wins against level " + std::to_string(better);
        Row(what.c_str(), Share(uneven.wins[0] * 100, uneven.wins[0] + uneven.wins[1]) + "%");
    }
    const int decided = even.wins[0] + even.wins[1];
    if (even.wins[0] * 100 < decided * 45 || even.wins[0] * 100 > decided * 55) {
        std::fprintf(stderr, "One side of the screen has an edge.\n");
        return 1;
    }
    return 0;
}
