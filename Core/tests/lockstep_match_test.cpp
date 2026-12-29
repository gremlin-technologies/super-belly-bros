#include <vector>

#include "MemoryLink.h"
#include "Test.h"
#include "sumo/KnownHashes.h"
#include "sumo/LockstepMatch.h"

using namespace sumo;
using test::LinkTrouble;
using test::MemoryLink;
using Status = LockstepMatch::Status;

namespace {

constexpr std::int64_t kSecond = 1000000000;

struct Pair {
    explicit Pair(LinkTrouble trouble = {}, std::uint64_t seed = 1, SimTuning second_tuning = {})
        : link(seed, trouble), matches{LockstepMatch(link.Side(0), 0), LockstepMatch(link.Side(1), 1, second_tuning)} {}

    // One turn is 1/60 second. The second copy draws two uneven frames in it.
    void Turn() {
        Draw(0, kSecond / 60);
        Draw(1, kSecond / 180);
        Draw(1, kSecond / 90);
        link.NextTurn();
    }
    void Draw(std::size_t player, std::int64_t nanoseconds) {
        matches[player].Advance(nanoseconds, [player](std::uint32_t tick) { return ScriptedInputs(tick)[player]; });
    }
    // Plays until both have reached the tick, or gives up.
    bool PlayTo(std::uint32_t tick, int most_turns) {
        for (int i = 0; i < most_turns; ++i) {
            if (matches[0].Current().tick >= tick && matches[1].Current().tick >= tick) {
                return true;
            }
            Turn();
        }
        return false;
    }

    MemoryLink link;
    LockstepMatch matches[2];
};

// What the match has to come to, worked out without any link.
std::uint64_t ExpectedHash(std::uint32_t ticks) {
    SimState state = StartState();
    for (std::uint32_t tick = 0; tick < ticks; ++tick) {
        state = Step(state, tick < LockstepMatch::kInputDelay ? SimInputs{} : ScriptedInputs(tick), {});
    }
    return HashState(state);
}

void CheckRightResult(const Pair& pair) {
    for (const LockstepMatch& match : pair.matches) {
        CHECK(match.GetStatus() == Status::kPlaying);
        CHECK_EQ(HashState(match.Current()), ExpectedHash(match.Current().tick));
    }
}

std::vector<std::uint8_t> Bytes(const InputPacket& packet) {
    InputPacket::Buffer bytes{};
    const std::size_t size = WritePacket(packet, bytes);
    return {bytes.data(), bytes.data() + size};
}

}  // namespace

TEST(LockstepMatch, TwoCopiesStayInStep) {
    Pair pair;
    CHECK(pair.PlayTo(10000, 10100));
    CheckRightResult(pair);
}

TEST(LockstepMatch, KnowsTheHashesOfRecentTicks) {
    Pair pair;
    CHECK(pair.PlayTo(500, 600));
    const LockstepMatch& match = pair.matches[0];
    const std::uint32_t now = match.Current().tick;
    std::uint64_t hash = 0;
    CHECK(match.FindHash(now, hash));
    CHECK_EQ(hash, HashState(match.Current()));
    CHECK(match.FindHash(now - LockstepMatch::kKept + 1, hash));
    CHECK_EQ(hash, ExpectedHash(now - LockstepMatch::kKept + 1));
    CHECK(!match.FindHash(now - LockstepMatch::kKept, hash));
    CHECK(!match.FindHash(now + 1, hash));
}

TEST(LockstepMatch, FinishesInStepWithATenthOfPacketsLost) {
    Pair pair({10, 0, 2});
    CHECK(pair.PlayTo(10000, 20000));
    CheckRightResult(pair);
}

TEST(LockstepMatch, FinishesInStepOnTerribleLinks) {
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Pair pair({40, 20, 15}, seed);
        CHECK(pair.PlayTo(1000, 60000));
        CheckRightResult(pair);
    }
}

TEST(LockstepMatch, WaitsForTheOtherPlayer) {
    MemoryLink link(1, {});
    LockstepMatch match(link.Side(0), 0);
    int asked = 0;
    for (int i = 0; i < 600; ++i) {
        CHECK_EQ(match.Advance(kSecond / 60, [&asked](std::uint32_t) {
            ++asked;
            return SimInput{};
        }), 0);
    }
    CHECK(match.GetStatus() == Status::kWaiting);
    CHECK_EQ(match.Current().tick, 0U);
    CHECK_EQ(asked, 0);
    // It keeps saying hello.
    CHECK(link.sent > 500);
}

TEST(LockstepMatch, PicksUpAgainAfterTheLinkWasCut) {
    Pair pair;
    CHECK(pair.PlayTo(300, 400));
    pair.link.Cut(true);
    for (int i = 0; i < 600; ++i) {
        pair.Turn();
    }
    const std::uint32_t stuck_at = pair.matches[0].Current().tick;
    CHECK(stuck_at < 320);
    pair.link.Cut(false);
    CHECK(pair.PlayTo(stuck_at + 600, 700));
    CheckRightResult(pair);
}

TEST(LockstepMatch, AsksForEveryPressOnceAndInOrder) {
    MemoryLink link(1, {});
    LockstepMatch first(link.Side(0), 0);
    LockstepMatch second(link.Side(1), 1);
    std::uint32_t expected = LockstepMatch::kInputDelay;
    for (int i = 0; i < 300; ++i) {
        first.Advance(kSecond / 45, [&expected](std::uint32_t tick) {
            CHECK_EQ(tick, expected);
            ++expected;
            return SimInput{};
        });
        second.Advance(kSecond / 45, [](std::uint32_t) { return SimInput{}; });
        link.NextTurn();
    }
    CHECK(expected > 300);
}

TEST(LockstepMatch, NoticesWhenTheCopiesDisagree) {
    SimTuning faster;
    faster.walk_speed = Fixed::FromInt(5);
    Pair pair({}, 1, faster);
    for (int i = 0; i < 120; ++i) {
        pair.Turn();
    }
    CHECK(pair.matches[0].GetStatus() == Status::kOutOfStep);
    CHECK(pair.matches[1].GetStatus() == Status::kOutOfStep);
    CHECK(pair.matches[0].Current().tick < 30);
}

// One made-up packet from the far future must not switch the check off.
TEST(LockstepMatch, NoticesEvenAfterAMadeUpHash) {
    SimTuning faster;
    faster.walk_speed = Fixed::FromInt(5);
    Pair pair({}, 1, faster);
    for (std::size_t to = 0; to < InputPacket::kPlayers; ++to) {
        for (const std::uint32_t hash_tick : {0xFFFFFFFFU, 1000U, 4U}) {
            InputPacket packet;
            packet.player = static_cast<std::uint8_t>(1 - to);
            packet.needs_tick = 3;
            packet.hash_tick = hash_tick;
            pair.link.Inject(to, Bytes(packet));
        }
    }
    for (int i = 0; i < 120; ++i) {
        pair.Turn();
    }
    CHECK(pair.matches[0].GetStatus() == Status::kOutOfStep);
    CHECK(pair.matches[1].GetStatus() == Status::kOutOfStep);
    CHECK(pair.matches[0].Current().tick < 30);
}

TEST(LockstepMatch, IgnoresBadAndMadeUpPackets) {
    Pair pair;
    Random random(9);
    for (int i = 0; i < 3000; ++i) {
        for (std::size_t to = 0; to < InputPacket::kPlayers; ++to) {
            std::vector<std::uint8_t> noise(random.Below(300));
            for (std::uint8_t& byte : noise) {
                byte = static_cast<std::uint8_t>(random.Below(256));
            }
            pair.link.Inject(to, noise);
            // Well formed, but it claims to know ticks nobody has played, or offers
            // presses for the far future.
            InputPacket packet;
            packet.player = static_cast<std::uint8_t>(1 - to);
            packet.hash_tick = 0;
            packet.hash = kStartHash;
            packet.needs_tick = 0xFFFFFFFF;
            pair.link.Inject(to, Bytes(packet));
            // A wrong hash for a tick the other side can't have played yet.
            packet.needs_tick = 3;
            packet.hash_tick = 0xFFFFFFFF;
            packet.hash = 1;
            pair.link.Inject(to, Bytes(packet));
            packet.hash_tick = 0;
            packet.hash = kStartHash;
            packet.needs_tick = 0;
            packet.first_tick = 0xFFFFFFF0;
            packet.input_count = 64;
            pair.link.Inject(to, Bytes(packet));
            // A copy that thinks it plays the same side.
            packet.player = static_cast<std::uint8_t>(to);
            packet.first_tick = pair.matches[to].Current().tick;
            pair.link.Inject(to, Bytes(packet));
        }
        pair.Turn();
    }
    CHECK(pair.matches[0].Current().tick > 2900);
    CheckRightResult(pair);
}
