#include "realtimewebrtc/buffering/frame_handle.hpp"
#include "realtimewebrtc/memory/packet_pool.hpp"

#include <array>
#include <cstddef>
#include <gtest/gtest.h>
#include <optional>
#include <vector>
#include <algorithm>
#include <utility>
#include <stdexcept>


using namespace realtimewebrtcstreamer;

template<std::size_t T>
std::array<PacketPool::SlotId, T> fillBuf(PacketPool& pool)
{
    std::array<PacketPool::SlotId, T> buffer {};

    for (size_t i = 0; i < T; i++)
    {
        auto t = pool.acquire();
        if (!t)
            throw std::runtime_error("Failed to acquire test slot");
        
        buffer[i] = *t;
    }

    return buffer;
};

bool canAcquireNSlots(PacketPool& pool, std::size_t n)
{
    std::vector<PacketPool::SlotId> acquired;
    acquired.reserve(n);

    for (std::size_t i = 0; i < n; ++i)
    {
        auto id = pool.acquire();

        if (!id)
        {
            for (auto slot : acquired)
                pool.release(slot);

            return false;
        }

        acquired.push_back(*id);
    }

    for (auto slot : acquired)
        pool.release(slot);

    return true;
}

TEST(F_H, ReleasesSlotsOnDestruction)
{
    PacketPool pool {8,64};

    auto buffer = fillBuf<3>(pool);

    {
        FrameHandle<8> fh (pool, buffer, 0);
    
        EXPECT_EQ(fh.getCountOfElements(), 3);
    }

    
    EXPECT_TRUE(canAcquireNSlots(pool, 8));
}

TEST(F_H, MoveConstructorTransfersOwnership)
{
    PacketPool pool {8,64};

    auto buffer = fillBuf<3>(pool);

    {
        FrameHandle<8> frameA(pool, buffer, 0);
        EXPECT_EQ(frameA.getCountOfElements(), 3);
        FrameHandle<8> frameB(std::move(frameA));
        EXPECT_EQ(frameA.getCountOfElements(), 0);
        EXPECT_EQ(frameB.getCountOfElements(), 3);
    }

    EXPECT_TRUE(canAcquireNSlots(pool, 8));
}

TEST(F_H, MoveAssignmentTransfersOwnership)
{
    PacketPool pool {8,64};

    auto buffer1 = fillBuf<3>(pool);
    auto buffer2 = fillBuf<2>(pool);

    {
        FrameHandle<8> frameA(pool, buffer1,0);
        FrameHandle<8> frameB(pool, buffer2,0);
        frameA = std::move(frameB);
        EXPECT_EQ(frameB.getCountOfElements(), 0);
        EXPECT_EQ(frameA.getCountOfElements(), 2);

        EXPECT_TRUE(canAcquireNSlots(pool, 6));
    }

    EXPECT_TRUE(canAcquireNSlots(pool, 8));
}

TEST(F_H, RejectsOversizedFrame)
{
    PacketPool pool {8,64};

    auto buffer1 = fillBuf<3>(pool);
    EXPECT_THROW(FrameHandle<2> frameA(pool, buffer1,0), std::invalid_argument);

    for (auto id : buffer1)
    {
        pool.release(id);
    }

    EXPECT_TRUE(canAcquireNSlots(pool, 8));
}

TEST(F_H, SelfMoveAssignment)
{
    PacketPool pool{8, 64};

    auto buffer = fillBuf<3>(pool);

    {
        FrameHandle<8> frame(pool, buffer, 12345);

        auto& sameFrame = frame;
        frame = std::move(sameFrame);

        EXPECT_EQ(frame.getCountOfElements(), 3);
        EXPECT_EQ(frame.getTimestamp(), 12345);

        auto slots = frame.slots();

        EXPECT_TRUE(std::equal(
            slots.begin(),
            slots.end(),
            buffer.begin()
        ));
    }

    EXPECT_TRUE(canAcquireNSlots(pool, 8));
}