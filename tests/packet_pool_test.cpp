#include "realtimewebrtc/memory/packet_pool.hpp"

#include <algorithm>
#include <array>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

using realtimewebrtcstreamer::PacketPool;

TEST(Memory, ReleaseAndReuse)
{
    constexpr std::size_t capacity = 4;
    PacketPool pool{capacity, 1500};

    std::array<PacketPool::SlotId, capacity> acquired{};

    for (std::size_t i = 0; i < capacity; ++i)
    {
        auto slotOpt = pool.acquire();
        ASSERT_TRUE(slotOpt.has_value());
        acquired[i] = slotOpt.value();
    }

    EXPECT_EQ(pool.acquire(), std::nullopt);

    const std::array<PacketPool::SlotId, capacity> releaseOrder = {
        acquired[2],
        acquired[0],
        acquired[3],
        acquired[1]
    };

    for (PacketPool::SlotId id : releaseOrder)
    {
        pool.release(id);
    }

    std::vector<PacketPool::SlotId> reused;
    reused.reserve(capacity);

    for (std::size_t i = 0; i < capacity; ++i)
    {
        auto slotOpt = pool.acquire();
        ASSERT_TRUE(slotOpt.has_value());
        reused.push_back(slotOpt.value());
    }

    EXPECT_EQ(reused[0], releaseOrder[0]);
    EXPECT_EQ(reused[1], releaseOrder[1]);
    EXPECT_EQ(reused[2], releaseOrder[2]);
    EXPECT_EQ(reused[3], releaseOrder[3]);

    EXPECT_EQ(pool.acquire(), std::nullopt);
}

TEST(Memory, BufferIsolation)
{
    PacketPool pool {3,16};

    std::array<std::byte, 3> bytes
    {
        std::byte(0xAA),
        std::byte(0xBB),
        std::byte(0xCC)
    };

    std::array<PacketPool::SlotId, 3> slots {};

    for(int i = 0; i < 3; i++)
    {
        auto t = pool.acquire();
        ASSERT_TRUE(t.has_value());

        slots[i] = t.value();
        std::span<std::byte> k = pool.getBuffer(slots[i]);
        
        std::ranges::fill(k, bytes[i]); 
        pool.commit(slots[i], 16); 
    }

    for (int i = 0; i < 3; i++)
    {
        std::span<const std::byte> packet = pool.getPacket(slots[i]);
        ASSERT_EQ(packet.size(), 16);

        for (std::byte b : packet)
        {
            EXPECT_EQ(b, bytes[i]);
        }
    }

    for (int i = 0; i < 3; i++)
    {
        pool.release(slots[i]);
    }
}

TEST(Memory, InvalidStateTransition)
{
    PacketPool pool {3, 16};

    EXPECT_THROW(pool.getBuffer(0), std::logic_error);
    EXPECT_THROW(pool.getPacket(0), std::logic_error);
    EXPECT_THROW(pool.commit(0, 16), std::logic_error);

    auto idOpt = pool.acquire();
    ASSERT_TRUE(idOpt.has_value());
    const PacketPool::SlotId id = idOpt.value();

    EXPECT_NO_THROW((void)pool.getBuffer(id));
    EXPECT_THROW(pool.getPacket(id), std::logic_error);
    EXPECT_NO_THROW((void)pool.commit(id, 16));

    EXPECT_THROW(pool.getBuffer(id), std::logic_error);
    EXPECT_NO_THROW((void)pool.getPacket(id));
    EXPECT_THROW(pool.commit(id, 16), std::logic_error);

    pool.release(id);
    EXPECT_THROW(pool.getPacket(id), std::logic_error);
}

TEST(Memory, RepeatedAcquireRelease)
{
    PacketPool pool {8, 64};

    for (int i = 0; i < 100'000; i++)
    {
        auto idOpt = pool.acquire();
        ASSERT_TRUE(idOpt.has_value());
        const PacketPool::SlotId id = idOpt.value();

        auto t = pool.getBuffer(id);
        const std::uint64_t expected = i;

        auto buffer = pool.getBuffer(id);
        std::memcpy(buffer.data(),&expected,sizeof(expected));
        pool.commit(id, 8);
        
        std::uint64_t actual = 0;
        auto packet = pool.getPacket(id);
        std::memcpy(&actual, packet.data(), sizeof(actual));

        EXPECT_EQ(actual, expected);

        pool.release(id);
    }
}

TEST(Memory, ConstructorValidation)
{
    EXPECT_THROW((PacketPool{0, 1500}), std::invalid_argument);
    EXPECT_THROW((PacketPool{8, 0}), std::invalid_argument);

    constexpr auto max = std::numeric_limits<std::size_t>::max();

    EXPECT_THROW((PacketPool{max, 2}), std::overflow_error);
}

TEST(Memory, AcquireAllSlots)
{
    PacketPool pool{4, 1500};

    for (std::size_t i = 0; i < 4; ++i)
    {
        auto id = pool.acquire();

        ASSERT_TRUE(id.has_value());
        EXPECT_EQ(*id, i);
    }
}

TEST(Memory, PoolExhaustion)
{
    PacketPool pool{2, 1500};

    ASSERT_TRUE(pool.acquire().has_value());
    ASSERT_TRUE(pool.acquire().has_value());

    EXPECT_FALSE(pool.acquire().has_value());
}

TEST(Memory, DoubleRelease)
{
    PacketPool pool{2, 1500};

    auto id = pool.acquire();
    ASSERT_TRUE(id.has_value());

    pool.release(*id);

    EXPECT_THROW(pool.release(*id), std::logic_error);
}

TEST(Memory, InvalidSlotId)
{
    PacketPool pool{2, 1500};

    constexpr PacketPool::SlotId invalidId = 100;

    EXPECT_THROW(pool.getBuffer(invalidId), std::out_of_range);
    EXPECT_THROW(pool.getPacket(invalidId), std::out_of_range);
    EXPECT_THROW(pool.commit(invalidId, 10), std::out_of_range);

    EXPECT_THROW(pool.release(invalidId), std::invalid_argument);
}

TEST(Memory, CommitPacket)
{
    PacketPool pool{1, 16};

    auto id = pool.acquire();
    ASSERT_TRUE(id.has_value());

    auto buffer = pool.getBuffer(*id);

    buffer[0] = std::byte{0x80};
    buffer[1] = std::byte{0x60};

    pool.commit(*id, 2);

    auto packet = pool.getPacket(*id);

    ASSERT_EQ(packet.size(), 2);

    EXPECT_EQ(packet[0], std::byte{0x80});
    EXPECT_EQ(packet[1], std::byte{0x60});
}

TEST(Memory, CommitOverflow)
{
    PacketPool pool{1, 16};

    auto id = pool.acquire();
    ASSERT_TRUE(id.has_value());

    EXPECT_THROW(pool.commit(*id, 17), std::out_of_range);

    // Failed commit must preserve RECEIVING state.
    EXPECT_NO_THROW((void)pool.getBuffer(*id));
    EXPECT_THROW(pool.getPacket(*id), std::logic_error);

    // Valid commit must still work.
    EXPECT_NO_THROW(pool.commit(*id, 16));

    auto packet = pool.getPacket(*id);
    EXPECT_EQ(packet.size(), 16);
}

TEST(Memory, ZeroLengthPacket)
{
    PacketPool pool{1, 1500};

    auto id = pool.acquire();
    ASSERT_TRUE(id.has_value());

    EXPECT_NO_THROW(pool.commit(*id, 0));

    auto packet = pool.getPacket(*id);

    EXPECT_TRUE(packet.empty());
    EXPECT_EQ(packet.size(), 0);
}

TEST(Memory, ReadOnlyPacket)
{
    using PacketView = decltype(
        std::declval<const PacketPool&>().getPacket(
            std::declval<PacketPool::SlotId>()));

    static_assert(
        std::is_same_v<PacketView, std::span<const std::byte>>);

    PacketPool pool{1, 32};

    auto id = pool.acquire();
    ASSERT_TRUE(id.has_value());

    auto buffer = pool.getBuffer(*id);

    buffer[0] = std::byte{0x11};
    buffer[1] = std::byte{0x22};
    buffer[2] = std::byte{0x33};

    pool.commit(*id, 3);

    const PacketPool& constPool = pool;

    auto packet = constPool.getPacket(*id);

    ASSERT_EQ(packet.size(), 3);

    EXPECT_EQ(packet[0], std::byte{0x11});
    EXPECT_EQ(packet[1], std::byte{0x22});
    EXPECT_EQ(packet[2], std::byte{0x33});
}

TEST(Memory, ContiguousStorage)
{
    constexpr std::size_t capacity = 4;
    constexpr std::size_t slotSize = 128;

    PacketPool pool{capacity, slotSize};

    std::array<std::span<std::byte>, capacity> buffers{};

    for (std::size_t i = 0; i < capacity; ++i)
    {
        auto id = pool.acquire();
        ASSERT_TRUE(id.has_value());

        buffers[i] = pool.getBuffer(*id);

        ASSERT_EQ(buffers[i].size(), slotSize);
    }

    for (std::size_t i = 1; i < capacity; ++i)
    {
        EXPECT_EQ(
            buffers[i].data(),
            buffers[i - 1].data() + slotSize
        );
    }
}