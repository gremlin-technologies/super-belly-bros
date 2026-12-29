#include "sumo/InputPacket.h"

namespace sumo {
namespace {

constexpr std::uint8_t kMark[2] = {'S', 'B'};

class Writer {
public:
    explicit Writer(std::uint8_t* bytes) : next_(bytes) {}

    void Put(std::uint64_t value, int size) {
        for (int i = 0; i < size; ++i) {
            *next_++ = static_cast<std::uint8_t>((value >> (8 * i)) & 0xFFU);
        }
    }

private:
    std::uint8_t* next_;
};

class Reader {
public:
    explicit Reader(const std::uint8_t* bytes) : next_(bytes) {}

    std::uint64_t Take(int size) {
        std::uint64_t value = 0;
        for (int i = 0; i < size; ++i) {
            value |= static_cast<std::uint64_t>(*next_++) << (8 * i);
        }
        return value;
    }
    std::uint8_t Byte() { return static_cast<std::uint8_t>(Take(1)); }
    std::uint32_t Tick() { return static_cast<std::uint32_t>(Take(4)); }
    std::int8_t Stick() {
        const int value = Byte();
        return static_cast<std::int8_t>(value < 128 ? value : value - 256);
    }

private:
    const std::uint8_t* next_;
};

}  // namespace

std::size_t WritePacket(const InputPacket& packet, InputPacket::Buffer& bytes) {
    const std::size_t count =
        packet.input_count < InputPacket::kMostInputs ? packet.input_count : InputPacket::kMostInputs;
    Writer writer(bytes.data());
    writer.Put(kMark[0], 1);
    writer.Put(kMark[1], 1);
    writer.Put(InputPacket::kVersion, 1);
    writer.Put(packet.player, 1);
    writer.Put(packet.needs_tick, 4);
    writer.Put(packet.hash_tick, 4);
    writer.Put(packet.hash, 8);
    writer.Put(packet.first_tick, 4);
    writer.Put(count, 1);
    // Unused, so the header can grow without moving anything.
    writer.Put(0, 1);
    for (std::size_t i = 0; i < count; ++i) {
        writer.Put(static_cast<std::uint8_t>(packet.inputs[i].move_x), 1);
        writer.Put(static_cast<std::uint8_t>(packet.inputs[i].move_y), 1);
        writer.Put(packet.inputs[i].buttons, 1);
    }
    return InputPacket::kHeaderSize + count * InputPacket::kInputSize;
}

bool ReadPacket(const std::uint8_t* bytes, std::size_t size, InputPacket& packet) {
    if (bytes == nullptr || size < InputPacket::kHeaderSize || size > InputPacket::kLargestSize) {
        return false;
    }
    Reader reader(bytes);
    const std::uint8_t mark_0 = reader.Byte();
    const std::uint8_t mark_1 = reader.Byte();
    const std::uint8_t version = reader.Byte();
    if (mark_0 != kMark[0] || mark_1 != kMark[1] || version != InputPacket::kVersion) {
        return false;
    }
    InputPacket read;
    read.player = reader.Byte();
    read.needs_tick = reader.Tick();
    read.hash_tick = reader.Tick();
    read.hash = reader.Take(8);
    read.first_tick = reader.Tick();
    read.input_count = reader.Byte();
    const std::uint8_t unused = reader.Byte();
    if (read.player >= InputPacket::kPlayers || unused != 0 ||
        size != InputPacket::kHeaderSize + read.input_count * InputPacket::kInputSize) {
        return false;
    }
    for (std::size_t i = 0; i < read.input_count; ++i) {
        SimInput& input = read.inputs[i];
        input.move_x = reader.Stick();
        input.move_y = reader.Stick();
        input.buttons = reader.Byte();
    }
    packet = read;
    return true;
}

}  // namespace sumo
