// Plays bot rounds, or whole matches, and prints what they look like in numbers. It can catch a change that
// breaks the pace. It can't say whether the game is fun.
//
//   sumo_feel_report <Tuning folder> [rounds] [seed] [players]
//   sumo_feel_report <Tuning folder> <matches> <seed> <players> matches
//   sumo_feel_report <Tuning folder> <rounds> <seed> 2 styles
//
// Fails when a round lasts over a minute, or when a seat wins 5 percentage points more or less than its fair share of the rounds
// between equal bots.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <numeric>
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
    std::array<int, kMostPlayers> wins{};
    int replays = 0;
    int stuck = 0;
    int shrunk = 0;
    int hits = 0;
    int perfect = 0;
    int launches = 0;
    int misses = 0;
    int teeters = 0;
    int saves = 0;
    int one_hit = 0;
    // Ring-outs, and how many of them someone gets the credit for.
    int outs = 0;
    int credits = 0;
    std::int64_t first_out = 0;
    // Hits at least 0.8 strong, and how far the other one flew before getting control back.
    std::int64_t full_hits = 0;
    std::int64_t full_flight = 0;
    // Of everyone who went out, at that moment.
    std::int64_t damage = 0;
};

void PlayRound(const SimTuning& tuning, const std::vector<bots::Skill>& skills, std::uint64_t seed,
               Totals& totals) {
    std::vector<bots::Bot> players;
    for (std::size_t i = 0; i < skills.size(); ++i) {
        players.emplace_back(skills[i], i, seed);
    }
    SimState state = StartState(static_cast<std::uint32_t>(skills.size()));
    bool anyone_out = false;
    int hits = 0;
    std::size_t flying = kMostPlayers;
    Vec2 flew_from;
    const auto land = [&]() {
        if (flying < kMostPlayers) {
            totals.full_flight += Length(state.wrestlers[flying].position - flew_from).Raw();
            totals.full_hits += 1;
            flying = kMostPlayers;
        }
    };
    while (state.reset == 0 && state.tick < kLongestRound) {
        EventList events;
        SimInputs inputs;
        for (std::size_t i = 0; i < players.size(); ++i) {
            inputs[i] = players[i].Press(state, tuning);
        }
        state = Step(state, inputs, tuning, &events);
        if (flying < kMostPlayers && (state.wrestlers[flying].recover == 0 || state.reset > 0)) {
            land();
        }
        for (const SimEvent& event : events) {
            switch (event.type) {
            case SimEvent::Type::kBellyHit:
                ++hits;
                land();
                if (event.strength > Fixed::FromRatio(8, 10)) {
                    flying = event.other;
                    flew_from = state.wrestlers[flying].position;
                }
                break;
            case SimEvent::Type::kPerfectBump: ++totals.perfect; break;
            case SimEvent::Type::kLaunched: ++totals.launches; break;
            case SimEvent::Type::kMissed: ++totals.misses; break;
            case SimEvent::Type::kTeeterStarted: ++totals.teeters; break;
            case SimEvent::Type::kSaved: ++totals.saves; break;
            case SimEvent::Type::kRingOut:
                ++totals.outs;
                totals.credits += event.other != SimEvent::kNobody ? 1 : 0;
                totals.damage += Damage(state.wrestlers[event.player]).Raw();
                totals.first_out += anyone_out ? 0 : state.tick;
                anyone_out = true;
                break;
            default: break;
            }
        }
    }
    totals.hits += hits;
    totals.one_hit += hits <= 1 ? 1 : 0;
    totals.ticks.push_back(state.tick);
    std::size_t winner = kMostPlayers;
    for (std::size_t i = 0; i < state.players; ++i) {
        winner = state.wrestlers[i].out == 0 ? i : winner;
    }
    totals.shrunk += RingNow(state, tuning).radius < RingRadius(state.players, tuning) ? 1 : 0;
    if (state.reset == 0) {
        ++totals.stuck;
    } else if (winner == kMostPlayers) {
        ++totals.replays;
    } else {
        ++totals.wins[winner];
    }
}

// value / over with one digit after the point.
std::string Share(std::int64_t value, std::int64_t over) {
    const std::int64_t tenths = over == 0 ? 0 : (value * 20 + over) / (over * 2);
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
}

void Row(const char* what, const std::string& value) { std::printf("| %s | %s |\n", what, value.c_str()); }

Totals Play(const SimTuning& tuning, const std::vector<bots::Skill>& skills, int rounds, std::uint64_t seed) {
    Totals totals;
    for (int round = 0; round < rounds; ++round) {
        PlayRound(tuning, skills, seed + static_cast<std::uint64_t>(round), totals);
    }
    std::sort(totals.ticks.begin(), totals.ticks.end());
    return totals;
}

// Whole matches, with every pause and countdown in them.
void ReportMatches(const SimTuning& tuning, std::size_t players, int matches, std::uint64_t seed) {
    std::vector<std::uint32_t> ticks;
    std::int64_t all = 0;
    std::int64_t rounds = 0;
    int most = 0;
    int shared = 0;
    int perfect = 0;
    int earned = 0;
    int used = 0;
    // Matches with a mega belly in them, and those that the first one to get it won.
    int with_mode = 0;
    int first_won = 0;
    // Only launches during a round. After it, nobody can be hit.
    int launched = 0;
    int landed = 0;
    int ended = 0;
    // Rounds with a ring-out, those with at most one hit in them, and the ring-outs.
    int decided = 0;
    int one_hit = 0;
    int outs = 0;
    std::int64_t damage = 0;
    for (int match = 0; match < matches; ++match) {
        std::vector<bots::Bot> bots;
        for (std::size_t i = 0; i < players; ++i) {
            bots.emplace_back(bots::kSkills[1], i, seed + static_cast<std::uint64_t>(match));
        }
        SimState state = StartMatch(static_cast<std::uint32_t>(players), tuning);
        int played = 1;
        // Who is on their way from a hit by one, with no other hit since.
        std::array<bool, kMostPlayers> flying{};
        std::uint8_t mega_hit = SimEvent::kNobody;
        std::uint8_t first = SimEvent::kNobody;
        std::array<bool, kMostPlayers> unused{};
        int hits = 0;
        while (state.won_by == 0 && state.tick < 20 * kLongestRound) {
            SimInputs inputs;
            for (std::size_t i = 0; i < players; ++i) {
                inputs[i] = bots[i].Press(state, tuning);
            }
            EventList events;
            const SimState before = state;
            state = Step(state, inputs, tuning, &events);
            for (const SimEvent& event : events) {
                played += event.type == SimEvent::Type::kRoundStarted ? 1 : 0;
                perfect += event.type == SimEvent::Type::kPerfectBlock || event.type == SimEvent::Type::kPerfectDodge ||
                                   event.type == SimEvent::Type::kPerfectBump
                               ? 1
                               : 0;
                if (event.type == SimEvent::Type::kMegaStarted) {
                    ++earned;
                    unused[event.player] = true;
                    first = first == SimEvent::kNobody ? event.player : first;
                } else if (event.type == SimEvent::Type::kMegaLaunched && state.reset == 0 && state.won_by == 0) {
                    ++launched;
                    used += unused[event.player] ? 1 : 0;
                    unused[event.player] = false;
                }
                if (event.type == SimEvent::Type::kMegaHit) {
                    ++landed;
                    mega_hit = event.other;
                } else if (event.type == SimEvent::Type::kBellyHit) {
                    // kMegaHit comes right before the kBellyHit it belongs to.
                    flying[event.player] = mega_hit == event.player;
                    flying[event.other] = mega_hit == event.other;
                    mega_hit = SimEvent::kNobody;
                    ++hits;
                } else if (event.type == SimEvent::Type::kRingOut) {
                    ended += flying[event.player] ? 1 : 0;
                    ++outs;
                    damage += Damage(state.wrestlers[event.player]).Raw();
                } else if (event.type == SimEvent::Type::kRoundStarted) {
                    flying.fill(false);
                    hits = 0;
                }
            }
            if (state.reset > 0 && before.reset == 0 && before.won_by == 0) {
                ++decided;
                one_hit += hits <= 1 ? 1 : 0;
            }
        }
        with_mode += first != SimEvent::kNobody ? 1 : 0;
        first_won += first != SimEvent::kNobody && state.won_by == first + 1U ? 1 : 0;
        std::size_t winners = 0;
        for (const Wrestler& wrestler : state.wrestlers) {
            winners += wrestler.wins > 0 ? 1U : 0U;
        }
        shared += winners == players ? 1 : 0;
        most = std::max(most, played);
        rounds += played;
        all += state.tick;
        ticks.push_back(state.tick);
    }
    std::sort(ticks.begin(), ticks.end());
    const auto at = [&ticks](std::size_t percent) {
        return Share(ticks[(ticks.size() - 1) * percent / 100], kTicksPerSecond) + " s";
    };
    std::printf("| %d matches, equal bots | |\n| --- | --- |\n", matches);
    Row("Match length, average", Share(all, static_cast<std::int64_t>(matches) * kTicksPerSecond) + " s");
    Row("Match length, short to long (10%, half, 90%)", at(10) + ", " + at(50) + ", " + at(90));
    Row("Rounds per match, average", Share(rounds, matches));
    Row("Rounds in the longest match", std::to_string(most));
    Row("Matches where everyone won a round", Share(shared * 100, matches) + "%");
    Row("Perfect blocks, dodges and bumps per match", Share(perfect, matches));
    Row("Matches with a mega belly in them", Share(with_mode * 100, matches) + "%");
    Row("Mega bellies earned per match", Share(earned, matches));
    Row("Earned ones that get used", Share(used * 100, earned) + "%");
    Row("Matches won by the first one who gets it", Share(first_won * 100, with_mode) + "%");
    Row("Launches in it per match", Share(launched, matches));
    Row("Launches in it that land", Share(landed * 100, launched) + "%");
    Row("Landed ones that send someone out", Share(ended * 100, landed) + "%");
    Row("Ring-outs that a mega belly caused", Share(ended * 100, outs) + "%");
    Row("Rounds over after one hit or none", Share(one_hit * 100, decided) + "%");
    Row("Damage of whoever goes out", Share(damage * 100, static_cast<std::int64_t>(outs) * Fixed::kOneRaw) + "%");
}

// How styles of playing do against someone who only attacks, and against someone who does a bit
// of everything.
void ReportStyles(const SimTuning& tuning, int rounds, std::uint64_t seed) {
    struct Style {
        const char* name;
        bots::Skill skill;
    };
    const bots::Skill usual = bots::kSkills[1];
    const auto with = [&usual](std::uint32_t guard, std::uint32_t reads, std::uint32_t attack) {
        bots::Skill skill = usual;
        skill.guard = guard;
        skill.reads = reads;
        skill.attack = attack;
        return skill;
    };
    const bots::Skill attacks = with(0, 0, 100);
    const Style styles[] = {
        {"Attacks, and blocks 10% of the time on a guess", with(10, 0, 100)},
        {"The same, and feels 1 launch in 4 coming", with(10, 25, 100)},
        {"The same with 1 in 2", with(10, 50, 100)},
        {"The same with 3 in 4", with(10, 75, 100)},
        {"Attacks, and blocks 60% of the time on a guess", with(60, 0, 100)},
        {"Never attacks first, blocks 60% on a guess", with(60, 0, 0)},
        {"The same, and feels 3 launches in 4 coming", with(60, 75, 0)},
        {"The same, but only 10% on a guess", with(10, 75, 0)},
    };
    // Everyone plays half of the rounds from each side.
    const auto share = [&](const bots::Skill& one, const bots::Skill& other) {
        const Totals left = Play(tuning, {one, other}, rounds / 2, seed);
        const Totals right = Play(tuning, {other, one}, rounds / 2, seed);
        const int won = left.wins[0] + right.wins[1];
        return Share(won * 100, won + left.wins[1] + right.wins[0]) + "%";
    };
    std::printf("| Rounds won, out of %d | Against only attacking | Against a bit of everything |\n", rounds / 2 * 2);
    std::printf("| --- | --- | --- |\n");
    std::printf("| Only attacks | | %s |\n", share(attacks, usual).c_str());
    for (const Style& style : styles) {
        std::printf("| %s | %s | %s |\n", style.name, share(style.skill, attacks).c_str(),
                    share(style.skill, usual).c_str());
    }
}

}  // namespace

int main(int count, char** words) {
    if (count < 2) {
        std::fprintf(stderr, "usage: sumo_feel_report <Tuning folder> [rounds] [seed] [players]\n");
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

    const auto players = static_cast<std::size_t>(
        std::min(std::max(count > 4 ? std::atoi(words[4]) : 2, 2), static_cast<int>(kMostPlayers)));

    if (count > 5 && std::string(words[5]) == "matches") {
        ReportMatches(tuning, players, rounds, seed);
        return 0;
    }

    if (count > 5 && std::string(words[5]) == "styles") {
        ReportStyles(tuning, rounds, seed);
        return 0;
    }

    const Totals even = Play(tuning, std::vector<bots::Skill>(players, bots::kSkills[1]), rounds, seed);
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
    Row("Damage of whoever goes out", Share(even.damage * 100, static_cast<std::int64_t>(even.outs) * Fixed::kOneRaw) + "%");
    Row("Teeters per round", Share(even.teeters, rounds));
    Row("Teeters saved", Share(even.saves * 100, even.teeters) + "%");
    const int decided = std::accumulate(even.wins.begin(), even.wins.end(), 0);
    if (players == 2) {
        Row("Rounds won from the left", Share(even.wins[0] * 100, decided) + "%");
    } else {
        std::string seats;
        for (std::size_t i = 0; i < players; ++i) {
            seats += (i == 0 ? "" : ", ") + Share(even.wins[i] * 100, decided) + "%";
        }
        Row("Rounds won from each seat", seats);
        Row("First one out, average", Share(even.first_out, static_cast<std::int64_t>(rounds) * kTicksPerSecond) + " s");
        Row("Ring-outs someone gets the credit for", Share(even.credits * 100, even.outs) + "%");
    }
    Row("Rounds replayed", Share(even.replays * 100, rounds) + "%");
    Row("Rounds that reach the shrinking ring", Share(even.shrunk * 100, rounds) + "%");
    for (const std::size_t better : {1U, 2U}) {
        if (players > 2) {
            break;
        }
        const Totals uneven = Play(tuning, {bots::kSkills[better], bots::kSkills[better - 1]}, rounds, seed);
        const std::string what = std::string("Rounds a bot of level ") + std::to_string(better + 1) +
                                 " wins against level " + std::to_string(better);
        Row(what.c_str(), Share(uneven.wins[0] * 100, uneven.wins[0] + uneven.wins[1]) + "%");
    }
    if (even.stuck > 0) {
        std::fprintf(stderr, "%d rounds don't end.\n", even.stuck);
        return 1;
    }
    for (std::size_t i = 0; i < players; ++i) {
        const int away = std::abs(even.wins[i] * static_cast<int>(players) - decided);
        if (away * 100 > decided * 5 * static_cast<int>(players)) {
            std::fprintf(stderr, "Some seats have an edge.\n");
            return 1;
        }
    }
    return 0;
}
