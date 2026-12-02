#include "realtimewebrtc/buffering/jitter_buffer.hpp"
#include "realtimewebrtc/buffering/jitter_entry.hpp"
#include "realtimewebrtc/memory/packet_pool.hpp"
#include "realtimewebrtc/buffering/frame_handle.hpp"

#include <cstddef>
#include <gtest/gtest.h>
#include <stdexcept>

using namespace realtimewebrtcstreamer;

class Jitter : public ::testing::Test
{
    protected:
        static constexpr std::size_t PoolCapacity = 32;
        static constexpr std::size_t BufferCapacity = 20;

        PacketPool pool {PoolCapacity, 64};
        JitterBuffer buffer_{BufferCapacity, pool};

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
        JitterBuffer localBuffer{BufferCapacity, pool};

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

    EXPECT_EQ(callbackCount, 0u);

    // TODO: Trigger recovery after reorder window expires.
    // Then expect:
    // callbackCount == 1
    // pool.available() == PoolCapacity
}