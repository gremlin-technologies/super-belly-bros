#include "Test.h"
#include "sumo/Seats.h"

using namespace sumo;

TEST(Seats, TheFirstToJoinPlaysTheLeftWrestler) {
    Seats seats;
    CHECK_EQ(seats.DeviceOf(0), Seats::kNobody);
    CHECK(seats.Join(7));
    CHECK_EQ(seats.Count(), 1U);
    CHECK(seats.Join(3));
    CHECK_EQ(seats.Count(), 2U);
    CHECK(!seats.IsFull());
    CHECK_EQ(seats.DeviceOf(0), 7);
    CHECK_EQ(seats.DeviceOf(1), 3);
    CHECK_EQ(seats.SeatOf(3), std::size_t{1});
    CHECK_EQ(seats.SeatOf(4), Seats::kSeats);
}

TEST(Seats, ASeatIsKeptAndAFifthDeviceWaits) {
    Seats seats;
    seats.Join(7);
    CHECK(!seats.Join(7));
    CHECK_EQ(seats.DeviceOf(1), Seats::kNobody);
    for (const std::int32_t device : {3, 5, 9}) {
        CHECK(seats.Join(device));
    }
    CHECK(seats.IsFull());
    CHECK(!seats.Join(4));
    CHECK_EQ(seats.Count(), 4U);
    CHECK_EQ(seats.DeviceOf(0), 7);
    CHECK_EQ(seats.DeviceOf(1), 3);
    CHECK_EQ(seats.DeviceOf(2), 5);
    CHECK_EQ(seats.DeviceOf(3), 9);
}

TEST(Seats, AnUnpluggedDeviceComesBackToItsSeat) {
    Seats seats;
    seats.Join(7);
    seats.Join(3);
    seats.Unplug(3);
    CHECK(seats.AnyoneUnplugged());
    CHECK(seats.IsUnplugged(1));
    CHECK(!seats.IsUnplugged(0));
    seats.PlugIn(3);
    CHECK(!seats.AnyoneUnplugged());
    CHECK_EQ(seats.DeviceOf(1), 3);
}

TEST(Seats, APressProvesTheDeviceIsBack) {
    Seats seats;
    seats.Join(7);
    seats.Join(3);
    seats.Unplug(3);
    // It kept its seat, so nobody new sat down.
    CHECK(!seats.Join(3));
    CHECK(!seats.AnyoneUnplugged());
    CHECK_EQ(seats.DeviceOf(1), 3);
}

TEST(Seats, AnotherDeviceCanTakeOverForAnUnpluggedOne) {
    Seats seats;
    seats.Join(7);
    // Even with a seat still free, it takes the one that was left.
    seats.Unplug(7);
    CHECK(seats.Join(5));
    CHECK_EQ(seats.DeviceOf(0), 5);
    CHECK(!seats.AnyoneUnplugged());
    // The old one is a stranger now, and may join as anyone else.
    seats.PlugIn(7);
    CHECK(seats.Join(7));
    CHECK_EQ(seats.DeviceOf(1), 7);
}

TEST(Seats, WhenSomeoneLeavesTheOthersMoveUp) {
    Seats seats;
    for (const std::int32_t device : {7, 3, 5, 9}) {
        seats.Join(device);
    }
    seats.Unplug(5);
    seats.Leave(3);
    CHECK_EQ(seats.Count(), 3U);
    CHECK_EQ(seats.DeviceOf(0), 7);
    CHECK_EQ(seats.DeviceOf(1), 5);
    CHECK(seats.IsUnplugged(1));
    CHECK_EQ(seats.DeviceOf(2), 9);
    CHECK_EQ(seats.DeviceOf(3), Seats::kNobody);
    seats.Leave(3);
    CHECK_EQ(seats.Count(), 3U);
}

TEST(Seats, UnpluggingAStrangerChangesNothing) {
    Seats seats;
    seats.Join(7);
    seats.Unplug(9);
    seats.Unplug(Seats::kNobody - 1);
    CHECK(!seats.AnyoneUnplugged());
}

TEST(Seats, EveryoneGetsReadyForThemselves) {
    Seats seats;
    CHECK(seats.AllReady());
    seats.Join(7);
    seats.Join(3);
    CHECK(!seats.AllReady());
    seats.SetReady(1, true);
    CHECK(!seats.IsReady(0));
    CHECK(!seats.AllReady());
    // It goes along when someone moves up.
    seats.Leave(7);
    CHECK(seats.IsReady(0));
    CHECK(seats.AllReady());
    // Taking over for someone means nothing has to be picked again.
    seats.Unplug(3);
    seats.Join(5);
    CHECK(seats.IsReady(0));
    seats.SetAllReady(false);
    CHECK(!seats.AllReady());
    seats.SetAllReady(true);
    CHECK(seats.AllReady());
    seats.Join(4);
    CHECK(!seats.IsReady(1));
}
