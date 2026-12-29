#include <vector>

#include "Test.h"
#include "sumo/InputPacket.h"
#include "sumo/Random.h"

using namespace sumo;

namespace {

InputPacket Example() {
    InputPacket packet;
    packet.player = 1;
    packet.needs_tick = 0x01020304;
    packet.hash_tick = 0xFFFFFFFF;
    packet.hash = 0x1122334455667788;
    packet.first_tick = 77;
    packet.input_count = 2;
    packet.inputs[0].move_x = -128;
    packet.inputs[0].move_y = 127;
    packet.inputs[1].move_x = -1;
    packet.inputs[1].buttons = 255;
    return packet;
}

}  // namespace

TEST(InputPacket, ReadsBackWhatWasWritten) {
    const InputPacket packet = Example();
    InputPacket::Buffer bytes{};
    const std::size_t size = WritePacket(packet, bytes);
    CHECK_EQ(size, InputPacket::kHeaderSize + 2 * InputPacket::kInputSize);
    InputPacket read;
    CHECK(ReadPacket(bytes.data(), size, read));
    CHECK_EQ(static_cast<int>(read.player), 1);
    CHECK_EQ(read.needs_tick, packet.needs_tick);
    CHECK_EQ(read.hash_tick, packet.hash_tick);
    CHECK_EQ(read.hash, packet.hash);
    CHECK_EQ(read.first_tick, packet.first_tick);
    CHECK_EQ(static_cast<int>(read.input_count), 2);
    CHECK(read.inputs[0] == packet.inputs[0]);
    CHECK(read.inputs[1] == packet.inputs[1]);
}

// The bytes themselves are pinned, since another compiler has to read them.
TEST(InputPacket, BytesAreTheSameEverywhere) {
    InputPacket::Buffer bytes{};
    const std::size_t size = WritePacket(Example(), bytes);
    const std::vector<std::uint8_t> expected = {
        'S',  'B',  1,    1,    0x04, 0x03, 0x02, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0x88, 0x77, 0x66, 0x55,
        0x44, 0x33, 0x22, 0x11, 77,   0,    0,    0,    2,    0,    0x80, 0x7F, 0,    0xFF, 0,    0xFF};
    CHECK(std::vector<std::uint8_t>(bytes.data(), bytes.data() + size) == expected);
}

TEST(InputPacket, RefusesEveryOtherLength) {
    std::vector<std::uint8_t> bytes(InputPacket::kLargestSize + 50, 0);
    InputPacket::Buffer good{};
    const std::size_t size = WritePacket(Example(), good);
    std::copy(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(size), bytes.begin());
    for (std::size_t length = 0; length <= bytes.size(); ++length) {
        // An exact-size copy, so the sanitizers notice a read past the end.
        const std::vector<std::uint8_t> cut(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(length));
        InputPacket read;
        CHECK_EQ(ReadPacket(cut.data(), cut.size(), read), length == size);
    }
    InputPacket read;
    CHECK(!ReadPacket(nullptr, 0, read));
}

TEST(InputPacket, RefusesTheWrongMarkVersionOrPlayer) {
    for (const std::size_t spot : {std::size_t{0}, std::size_t{1}, std::size_t{2}, std::size_t{3}, std::size_t{25}}) {
        InputPacket::Buffer bytes{};
        const std::size_t size = WritePacket(Example(), bytes);
        bytes[spot] = static_cast<std::uint8_t>(bytes[spot] + 1);
        InputPacket read;
        CHECK(!ReadPacket(bytes.data(), size, read));
        CHECK_EQ(read.needs_tick, 0U);
    }
}

TEST(InputPacket, SurvivesRandomBytes) {
    Random random(5);
    for (int i = 0; i < 200000; ++i) {
        const std::uint32_t length = random.Below(InputPacket::kLargestSize + 20);
        std::vector<std::uint8_t> bytes(length);
        for (std::uint8_t& byte : bytes) {
            byte = static_cast<std::uint8_t>(random.Below(256));
        }
        // Half of them get past the first checks.
        if (length >= 4 && i % 2 == 0) {
            bytes[0] = 'S';
            bytes[1] = 'B';
            bytes[2] = InputPacket::kVersion;
            bytes[3] = static_cast<std::uint8_t>(i % 4 / 2);
        }
        InputPacket read;
        if (ReadPacket(bytes.data(), bytes.size(), read)) {
            CHECK(read.player < InputPacket::kPlayers);
            CHECK(read.input_count <= InputPacket::kMostInputs);
        }
    }
}
