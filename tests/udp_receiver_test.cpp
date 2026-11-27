#include "realtimewebrtc/memory/packet_pool.hpp"
#include "realtimewebrtc/network/udp_receiver.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

using namespace realtimewebrtcstreamer;
using namespace std::chrono_literals;

namespace {

constexpr auto kTimeout = 5s;

struct TestState {
    bool timedOut = false;
    bool completed = false;
    std::exception_ptr completionError;
};

void configureCompletion(UdpReceiver& udp, TestState& state)
{
    udp.setCompletionCallback([&state](std::exception_ptr error) {
        state.completed = true;
        state.completionError = error;
    });
}

void configureTimeout(
    asio::steady_timer& timer,
    UdpReceiver& udp,
    TestState& state)
{
    timer.async_wait([&](const asio::error_code& ec) {
        if (!ec) {
            state.timedOut = true;
            udp.stop();
        }
    });
}

void expectCleanCompletion(const TestState& state)
{
    EXPECT_FALSE(state.timedOut);
    EXPECT_TRUE(state.completed);
    EXPECT_EQ(state.completionError, nullptr);
}

asio::ip::udp::endpoint loopback(std::uint16_t port)
{
    return {
        asio::ip::address_v4::loopback(),
        port
    };
}

void sendByte(
    asio::ip::udp::socket& sender,
    const asio::ip::udp::endpoint& endpoint,
    std::byte value)
{
    sender.send_to(
        asio::buffer(&value, sizeof(value)),
        endpoint
    );
}

}

TEST(UDP, ReceiveSinglePacket)
{
    asio::io_context io;
    PacketPool pool(4, 64);
    UdpReceiver udp(io, 5001, pool);

    constexpr std::array<std::byte, 4> expected{
        std::byte{0xAA},
        std::byte{0xBB},
        std::byte{0xCC},
        std::byte{0xDD}
    };

    std::vector<std::byte> received;
    TestState state;

    asio::steady_timer timer(io, kTimeout);

    configureCompletion(udp, state);
    configureTimeout(timer, udp, state);

    udp.setCallback([&](PacketPool::SlotId id) {
        const auto packet = pool.getPacket(id);

        received.assign(packet.begin(), packet.end());

        pool.release(id);

        udp.stop();
        timer.cancel();
    });

    udp.start();

    asio::ip::udp::socket sender(io, asio::ip::udp::v4());
    sender.send_to(asio::buffer(expected), loopback(5001));

    io.run();

    expectCleanCompletion(state);

    ASSERT_EQ(received.size(), expected.size());
    EXPECT_TRUE(std::ranges::equal(received, expected));
}


TEST(UDP, ReceiveMultiplePackets)
{
    asio::io_context io;
    PacketPool pool(4, 64);
    UdpReceiver udp(io, 5002, pool);

    constexpr std::size_t packetCount = 10;

    std::vector<std::byte> received;
    received.reserve(packetCount);

    TestState state;
    asio::steady_timer timer(io, kTimeout);

    configureCompletion(udp, state);
    configureTimeout(timer, udp, state);

    udp.setCallback([&](PacketPool::SlotId id) {
        const auto packet = pool.getPacket(id);

        if (packet.size() == 1) {
            received.push_back(packet[0]);
        }

        pool.release(id);

        if (received.size() == packetCount) {
            udp.stop();
            timer.cancel();
        }
    });

    udp.start();

    asio::ip::udp::socket sender(io, asio::ip::udp::v4());

    for (std::size_t i = 0; i < packetCount; ++i) {
        sendByte(
            sender,
            loopback(5002),
            static_cast<std::byte>(i + 1)
        );
    }

    io.run();

    expectCleanCompletion(state);
    ASSERT_EQ(received.size(), packetCount);

    std::ranges::sort(received);

    for (std::size_t i = 0; i < packetCount; ++i) {
        EXPECT_EQ(
            received[i],
            static_cast<std::byte>(i + 1)
        );
    }
}


TEST(UDP, SlotOwnership)
{
    asio::io_context io;
    PacketPool pool(2, 64);
    UdpReceiver udp(io, 5003, pool);

    std::vector<PacketPool::SlotId> ownedSlots;
    std::vector<std::byte> received;

    TestState state;
    asio::steady_timer timer(io, kTimeout);

    configureCompletion(udp, state);
    configureTimeout(timer, udp, state);

    udp.setCallback([&](PacketPool::SlotId id) {
        ownedSlots.push_back(id);

        const auto packet = pool.getPacket(id);
        ASSERT_EQ(packet.size(), 1u);

        received.push_back(packet[0]);

        if (ownedSlots.size() == 2) {
            udp.stop();
            timer.cancel();
        }
    });

    udp.start();

    asio::ip::udp::socket sender(io, asio::ip::udp::v4());

    sendByte(sender, loopback(5003), std::byte{0x11});
    sendByte(sender, loopback(5003), std::byte{0x22});

    io.run();

    expectCleanCompletion(state);

    ASSERT_EQ(ownedSlots.size(), 2u);
    ASSERT_EQ(received.size(), 2u);

    EXPECT_NE(ownedSlots[0], ownedSlots[1]);

    EXPECT_EQ(received[0], std::byte{0x11});
    EXPECT_EQ(received[1], std::byte{0x22});

    for (const auto id : ownedSlots) {
        pool.release(id);
    }

    const auto first = pool.acquire();
    const auto second = pool.acquire();

    ASSERT_TRUE(first.has_value());
    ASSERT_TRUE(second.has_value());

    EXPECT_NE(*first, *second);

    pool.release(*first);
    pool.release(*second);
}


TEST(UDP, PoolExhaustionRecovery)
{
    asio::io_context io;
    PacketPool pool(1, 64);
    UdpReceiver udp(io, 5004, pool);

    std::vector<std::byte> received;
    std::vector<PacketPool::SlotId> ownedSlots;

    int exhaustionCalls = 0;

    TestState state;
    asio::steady_timer timer(io, kTimeout);

    configureCompletion(udp, state);
    configureTimeout(timer, udp, state);

    udp.setCallback([&](PacketPool::SlotId id) {
        const auto packet = pool.getPacket(id);

        ASSERT_EQ(packet.size(), 1u);
        received.push_back(packet[0]);

        ownedSlots.push_back(id);

        if (received.size() == 2) {
            pool.release(id);
            ownedSlots.pop_back();

            udp.stop();
            timer.cancel();
        }
    });

    udp.setPoolExhaustedCallback([&]() {
        ++exhaustionCalls;

        if (!ownedSlots.empty()) {
            pool.release(ownedSlots.front());
            ownedSlots.erase(ownedSlots.begin());
        }
    });

    udp.start();

    asio::ip::udp::socket sender(io, asio::ip::udp::v4());

    sendByte(sender, loopback(5004), std::byte{0xAA});
    sendByte(sender, loopback(5004), std::byte{0xBB});

    io.run();

    expectCleanCompletion(state);

    ASSERT_EQ(received.size(), 2u);
    EXPECT_EQ(received[0], std::byte{0xAA});
    EXPECT_EQ(received[1], std::byte{0xBB});

    EXPECT_EQ(exhaustionCalls, 1);
    EXPECT_TRUE(ownedSlots.empty());

    const auto available = pool.acquire();
    ASSERT_TRUE(available.has_value());
    pool.release(*available);
}


TEST(UDP, PoolExhaustionFailure)
{
    asio::io_context io;
    PacketPool pool(1, 64);
    UdpReceiver udp(io, 5005, pool);

    std::vector<PacketPool::SlotId> ownedSlots;

    int exhaustionCalls = 0;

    TestState state;
    asio::steady_timer timer(io, kTimeout);

    udp.setCompletionCallback([&](std::exception_ptr error)
    {
        state.completed = true;
        state.completionError = error;

        timer.cancel();
    });

    configureTimeout(timer, udp, state);

    udp.setCallback([&](PacketPool::SlotId id) {
        // Keep ownership, forcing exhaustion on next acquire.
        ownedSlots.push_back(id);
    });

    udp.setPoolExhaustedCallback([&]() {
        ++exhaustionCalls;

    });

    udp.start();

    asio::ip::udp::socket sender(io, asio::ip::udp::v4());
    sendByte(sender, loopback(5005), std::byte{0xAA});

    io.run();

    EXPECT_FALSE(state.timedOut);
    EXPECT_TRUE(state.completed);
    ASSERT_NE(state.completionError, nullptr);
    EXPECT_EQ(exhaustionCalls, 1);

    try {
        std::rethrow_exception(state.completionError);
        FAIL() << "Expected std::runtime_error";
    }
    catch (const std::runtime_error& ex) {
        EXPECT_STREQ(
            ex.what(),
            "PacketPool exhausted: unable to reclaim a slot"
        );
    }
    catch (...) {
        FAIL() << "Unexpected exception type";
    }

    for (const auto id : ownedSlots) {
        pool.release(id);
    }
}


TEST(UDP, StopWhileReceiving)
{
    asio::io_context io;
    PacketPool pool(4, 64);
    UdpReceiver udp(io, 5006, pool);

    int receivedCount = 0;

    TestState state;
    asio::steady_timer timer(io, 10ms);

    configureCompletion(udp, state);

    udp.setCallback([&](PacketPool::SlotId id) {
        ++receivedCount;
        pool.release(id);
    });

    timer.async_wait([&](const asio::error_code& ec) {
        if (!ec) {
            udp.stop();
        }
    });

    udp.start();
    io.run();

    EXPECT_EQ(receivedCount, 0);
    EXPECT_TRUE(state.completed);
    EXPECT_EQ(state.completionError, nullptr);

    std::vector<PacketPool::SlotId> acquired;

    for (int i = 0; i < 4; ++i) {
        const auto id = pool.acquire();
        ASSERT_TRUE(id.has_value());
        acquired.push_back(*id);
    }

    EXPECT_FALSE(pool.acquire().has_value());

    for (const auto id : acquired) {
        pool.release(id);
    }
}


TEST(UDP, CompletionCallback)
{
    asio::io_context io;
    PacketPool pool(4, 64);
    UdpReceiver udp(io, 5007, pool);

    int completionCalls = 0;
    std::exception_ptr completionError;

    asio::steady_timer timer(io, 10ms);

    udp.setCompletionCallback([&](std::exception_ptr error) {
        ++completionCalls;
        completionError = error;
    });

    timer.async_wait([&](const asio::error_code& ec) {
        if (!ec) {
            udp.stop();
        }
    });

    udp.start();
    io.run();

    EXPECT_EQ(completionCalls, 1);
    EXPECT_EQ(completionError, nullptr);
}