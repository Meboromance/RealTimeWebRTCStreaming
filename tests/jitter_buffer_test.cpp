#include "realtimewebrtc/buffering/jitter_buffer.hpp"
#include "realtimewebrtc/buffering/jitter_buffer_config.hpp"
#include "realtimewebrtc/buffering/jitter_entry.hpp"
#include "realtimewebrtc/memory/packet_pool.hpp"

#include <chrono>
#include <cstddef>
#include <gtest/gtest.h>
#include <stdexcept>
#include <thread>

using namespace realtimewebrtcstreamer;

class Jitter : public ::testing::Test
{
    protected:
        static constexpr std::size_t PoolCapacity = 32;
        static constexpr std::size_t BufferCapacity = 20;

        JitterBufferConfig config {};

        PacketPool pool {PoolCapacity, 64};
        JitterBuffer buffer_{BufferCapacity, pool, config};

        JitterEntry makeEntry(std::uint16_t sequence,
            std::uint32_t timestamp, bool marker)
        {
            auto id = pool.acquire();
            if (!id)
                throw std::runtime_error("PacketPool exhausted");

            pool.commit(*id, 64);

            JitterEntry entry {
                .id = *id,
                .sequenceNumber = sequence,
                .timestamp = timestamp,
                .marker = marker
            };

            return entry;
        };
};

TEST_F(Jitter, InOrderFrame)
{
    std::size_t callbackCount = 0;

    buffer_.setFrameCallback([&](FrameHandle<20> frame)
    {
        ++callbackCount;

        EXPECT_EQ(frame.getTimestamp(), 2000u);
        EXPECT_EQ(frame.getCountOfElements(), 3u);
    });

    buffer_.push(makeEntry(100, 1000, true));

    buffer_.push(makeEntry(101, 2000, false));
    buffer_.push(makeEntry(102, 2000, false));
    buffer_.push(makeEntry(103, 2000, true));

    EXPECT_EQ(callbackCount, 1u);
    EXPECT_EQ(pool.available(), PoolCapacity);
}

TEST_F(Jitter, OutOfOrderFrame)
{
    std::size_t callbackCount = 0;

    buffer_.setFrameCallback([&](FrameHandle<20> frame)
    {
        ++callbackCount;
        EXPECT_EQ(frame.getTimestamp(), 2000u);
        EXPECT_EQ(frame.getCountOfElements(), 3u);
    });

    buffer_.push(makeEntry(100, 1000, true));

    buffer_.push(makeEntry(101, 2000, false));
    buffer_.push(makeEntry(103, 2000, true));

    EXPECT_EQ(callbackCount, 0);
    buffer_.push(makeEntry(102, 2000, false));
    EXPECT_EQ(callbackCount, 1);

    EXPECT_EQ(pool.available(), PoolCapacity);
}

TEST_F(Jitter, DuplicatePacket)
{
    std::size_t callbackCount = 0;

    buffer_.setFrameCallback([&](FrameHandle<20> frame)
    {
        ++callbackCount;
        EXPECT_EQ(frame.getTimestamp(), 2000u);
        EXPECT_EQ(frame.getCountOfElements(), 3u);
    });

    buffer_.push(makeEntry(100, 1000, true));

    buffer_.push(makeEntry(101, 2000, false));
    buffer_.push(makeEntry(102, 2000, false));

    EXPECT_EQ(pool.available(), 30);
    buffer_.push(makeEntry(102, 2000, false));
    EXPECT_EQ(pool.available(), 30);

    buffer_.push(makeEntry(103, 2000, true));

    EXPECT_EQ(callbackCount, 1);
    EXPECT_EQ(pool.available(), PoolCapacity);
}

TEST_F(Jitter, SequenceWraparound)
{
    std::size_t callbackCount = 0;

    buffer_.setFrameCallback([&](FrameHandle<20> frame)
    {
        ++callbackCount;
        EXPECT_EQ(frame.getTimestamp(), 2000u);
        EXPECT_EQ(frame.getCountOfElements(), 3u);
    });

    buffer_.push(makeEntry(65533, 1000, true));

    buffer_.push(makeEntry(65534, 2000, false));
    buffer_.push(makeEntry(65535, 2000, false));

    EXPECT_EQ(callbackCount, 0u);
    buffer_.push(makeEntry(0, 2000, true));

    EXPECT_EQ(callbackCount, 1);
    EXPECT_EQ(pool.available(), PoolCapacity);
}

TEST_F(Jitter, IncompleteFrame)
{
    std::size_t callbackCount = 0;

    buffer_.setFrameCallback([&](FrameHandle<20> frame)
    {
        ++callbackCount;
        EXPECT_EQ(frame.getTimestamp(), 2000u);
        EXPECT_EQ(frame.getCountOfElements(), 3u);
    });

    buffer_.push(makeEntry(100, 1000, true));
    buffer_.push(makeEntry(101, 2000, false));
    buffer_.push(makeEntry(103, 2000, true));

    EXPECT_EQ(callbackCount, 0);
    EXPECT_EQ(pool.available(), 30);
}

TEST_F(Jitter, ResetReleasesPackets)
{
    std::size_t callbackCount = 0;

    buffer_.setFrameCallback([&](FrameHandle<20> frame)
    {
        ++callbackCount;
        EXPECT_EQ(frame.getTimestamp(), 3000u);
        EXPECT_EQ(frame.getCountOfElements(), 2u);
    });

    buffer_.push(makeEntry(100, 1000, true));

    buffer_.push(makeEntry(101, 2000, false));
    buffer_.push(makeEntry(103, 2000, true));

    EXPECT_EQ(pool.available(), PoolCapacity - 2);

    buffer_.reset();

    EXPECT_EQ(pool.available(), PoolCapacity);
    EXPECT_EQ(callbackCount, 0u);

    buffer_.push(makeEntry(200, 2000, true));

    EXPECT_EQ(pool.available(), PoolCapacity);

    buffer_.push(makeEntry(201, 3000, false));
    buffer_.push(makeEntry(202, 3000, true));

    EXPECT_EQ(callbackCount, 1u);
    EXPECT_EQ(pool.available(), PoolCapacity);
}

TEST_F(Jitter, DestructorReleasesPackets)
{
    EXPECT_EQ(pool.available(), PoolCapacity);

    {
        JitterBufferConfig config {};
        JitterBuffer localBuffer{BufferCapacity, pool, config};

        auto startup = makeEntry(100, 1000, true);
        localBuffer.push(startup);

        localBuffer.push(makeEntry(101, 2000, false));
        localBuffer.push(makeEntry(103, 2000, true));

        EXPECT_EQ(pool.available(), PoolCapacity - 2);
    }

    EXPECT_EQ(pool.available(), PoolCapacity);
}

TEST_F(Jitter, PacketLossRecovery)
{
    std::size_t callbackCount = 0;

    buffer_.setFrameCallback([&](FrameHandle<20> frame)
    {
        ++callbackCount;

        EXPECT_EQ(frame.getTimestamp(), 3000u);
        EXPECT_EQ(frame.getCountOfElements(), 2u);
    });

    buffer_.push(makeEntry(100, 1000, true));

    buffer_.push(makeEntry(101, 2000, false));
    buffer_.push(makeEntry(103, 2000, true));

    EXPECT_EQ(callbackCount, 0u);

    buffer_.push(makeEntry(104, 3000, false));
    buffer_.push(makeEntry(105, 3000, true));

    EXPECT_EQ(callbackCount, 1u);
    EXPECT_EQ(pool.available(), PoolCapacity);

    const auto stats = buffer_.stats();

    EXPECT_EQ(stats.receivedPackets, 5u);
    EXPECT_EQ(stats.droppedPackets, 3u);
    EXPECT_EQ(stats.deliveredFrames, 1u);
    EXPECT_EQ(stats.droppedFramesNewerFrame, 1u);
}

TEST_F(Jitter, ReorderWindowExceeded)
{
    std::size_t callbackCount = 0;

    buffer_.setFrameCallback([&](FrameHandle<20> frame)
    {
        ++callbackCount;
    });

    buffer_.push(makeEntry(100, 1000, true));

    buffer_.push(makeEntry(101, 2000, false));
    buffer_.push(makeEntry(103, 2000, false));
    buffer_.push(makeEntry(104, 2000, false));
    buffer_.push(makeEntry(105, 2000, false));
    buffer_.push(makeEntry(106, 2000, false));
    buffer_.push(makeEntry(107, 2000, false));

    EXPECT_EQ(callbackCount, 0u);
    EXPECT_EQ(pool.available(), PoolCapacity);

    const auto stats = buffer_.stats();

    EXPECT_EQ(stats.receivedPackets, 7u);
    EXPECT_EQ(stats.droppedPackets, 7u);
    EXPECT_EQ(stats.deliveredFrames, 0u);
    EXPECT_EQ(stats.droppedFramesNewerFrame, 0u);
    EXPECT_EQ(stats.droppedFramesWindow, 1);
}

TEST_F(Jitter, ReorderTimeoutExpired)
{
    std::size_t callbackCount = 0;

    buffer_.setFrameCallback([&](FrameHandle<20> frame)
    {
        ++callbackCount;
    });

    buffer_.push(makeEntry(100, 1000, true));

    buffer_.push(makeEntry(101, 2000, false));
    buffer_.push(makeEntry(103, 2000, true));

    const auto stats = buffer_.stats();

    EXPECT_EQ(callbackCount, 0u);
    EXPECT_EQ(stats.deliveredFrames, 0u);

    auto deadline = buffer_.nextDeadline();
    buffer_.expire(*deadline);

    const auto newstats = buffer_.stats();

    EXPECT_EQ(newstats.receivedPackets, 3u);
    EXPECT_EQ(newstats.droppedPackets, 3u);
    EXPECT_EQ(newstats.deliveredFrames, 0u);
    EXPECT_EQ(newstats.droppedFramesTimeout, 1u);
    EXPECT_EQ(newstats.droppedFramesNewerFrame, 0);
    EXPECT_EQ(newstats.droppedFramesWindow, 0);

    EXPECT_EQ(pool.available(), PoolCapacity);
}

TEST_F(Jitter, LatePacketAfterDiscard)
{
    std::size_t callbackCount = 0;

    buffer_.setFrameCallback([&](FrameHandle<20> frame)
    {
        EXPECT_EQ(frame.getTimestamp(), 3000u);
        EXPECT_EQ(frame.getCountOfElements(), 2u);
        ++callbackCount;
    });

    buffer_.push(makeEntry(100, 1000, true));

    buffer_.push(makeEntry(101, 2000, false));
    buffer_.push(makeEntry(103, 2000, true));

    auto deadline = buffer_.nextDeadline();
    buffer_.expire(*deadline);

    buffer_.push(makeEntry(102, 2000, false));

    buffer_.push(makeEntry(104, 3000, false));
    buffer_.push(makeEntry(105, 3000, true));

    EXPECT_EQ(callbackCount, 1u);

    const auto newstats = buffer_.stats();

    EXPECT_EQ(newstats.receivedPackets, 6u);
    EXPECT_EQ(newstats.droppedPackets, 4u);
    EXPECT_EQ(newstats.deliveredFrames, 1u);
    EXPECT_EQ(newstats.droppedFramesTimeout, 1u);
    EXPECT_EQ(newstats.droppedFramesNewerFrame, 0);
    EXPECT_EQ(newstats.droppedFramesWindow, 0);

    EXPECT_EQ(pool.available(), PoolCapacity);
}

TEST_F(Jitter, ResetStatistics)
{
    std::size_t callbackCount = 0;

    buffer_.setFrameCallback([&](FrameHandle<20>)
    {
        ++callbackCount;
    });

    buffer_.push(makeEntry(100, 1000, true));

    buffer_.push(makeEntry(101, 2000, false));
    buffer_.push(makeEntry(102, 2000, true));

    EXPECT_EQ(callbackCount, 1u);

    const auto statsBefore = buffer_.stats();

    EXPECT_EQ(statsBefore.receivedPackets, 3u);
    EXPECT_EQ(statsBefore.droppedPackets, 1u);
    EXPECT_EQ(statsBefore.deliveredFrames, 1u);

    buffer_.reset();

    const auto statsAfter = buffer_.stats();

    EXPECT_EQ(statsAfter.receivedPackets, 0u);
    EXPECT_EQ(statsAfter.droppedPackets, 0u);
    EXPECT_EQ(statsAfter.deliveredFrames, 0u);
    EXPECT_EQ(statsAfter.droppedFramesTimeout, 0u);
    EXPECT_EQ(statsAfter.droppedFramesWindow, 0u);
    EXPECT_EQ(statsAfter.droppedFramesNewerFrame, 0u);

    EXPECT_EQ(pool.available(), PoolCapacity);

    buffer_.push(makeEntry(200, 3000, true));

    buffer_.push(makeEntry(201, 4000, false));
    buffer_.push(makeEntry(202, 4000, true));

    EXPECT_EQ(callbackCount, 2u);

    const auto statsNewSession = buffer_.stats();

    EXPECT_EQ(statsNewSession.receivedPackets, 3u);
    EXPECT_EQ(statsNewSession.droppedPackets, 1u);
    EXPECT_EQ(statsNewSession.deliveredFrames, 1u);

    EXPECT_EQ(pool.available(), PoolCapacity);
}