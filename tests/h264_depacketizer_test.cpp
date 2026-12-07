#include <gtest/gtest.h>

#include "realtimewebrtc/codec/h264_depacketizer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <span>
#include <vector>

using namespace realtimewebrtcstreamer;

namespace
{
    constexpr std::uint32_t Timestamp = 123456;
    constexpr std::size_t PoolCapacity = 32;
    constexpr std::size_t MaxDatagramSize = 1500;

    using Frame = FrameHandle<MaxPacketsPerFrame>;

    struct TestContext
    {
        PacketPool pool{PoolCapacity, MaxDatagramSize};
        H264Depacketizer depacketizer;
        AccessUnit output;

        PacketPool::SlotId addPacket(std::uint16_t sequence, std::uint32_t timestamp,
            std::span<const std::uint8_t> payload)
        {
            auto id = pool.acquire();

            if (!id)
                throw std::runtime_error("PacketPool exhausted");

            auto buffer = pool.getBuffer(*id);

            const std::size_t packetSize = 12 + payload.size();

            if (packetSize > buffer.size())
                throw std::runtime_error("RTP packet too large");

            // RTP version 2
            buffer[0] = std::byte{0x80};

            // Payload type 96
            buffer[1] = std::byte{96};

            buffer[2] = std::byte{static_cast<std::uint8_t>(sequence >> 8)};
            buffer[3] = std::byte{static_cast<std::uint8_t>(sequence)};

            buffer[4] = std::byte{static_cast<std::uint8_t>(timestamp >> 24)};
            buffer[5] = std::byte{static_cast<std::uint8_t>(timestamp >> 16)};
            buffer[6] = std::byte{static_cast<std::uint8_t>(timestamp >> 8)};
            buffer[7] = std::byte{static_cast<std::uint8_t>(timestamp)};

            // SSRC = 1
            buffer[8]  = std::byte{0};
            buffer[9]  = std::byte{0};
            buffer[10] = std::byte{0};
            buffer[11] = std::byte{1};

            for (std::size_t i = 0; i < payload.size(); ++i)
            {
                buffer[12 + i] = std::byte{payload[i]};
            }

            pool.commit(*id, packetSize);

            return *id;
        }

        PacketPool::SlotId addPacket(
            std::uint16_t sequence,
            std::initializer_list<std::uint8_t> payload)
        {
            return addPacket(
                sequence,
                Timestamp,
                std::span<const std::uint8_t>(
                    payload.begin(), payload.size()));
        }
    };

    std::vector<std::uint8_t> collectNal(
        const AccessUnit& output,
        std::size_t nalIndex)
    {
        const auto& nal = output.nalUnits[nalIndex];

        std::vector<std::uint8_t> result;

        if (nal.hasReconstructedHeader)
        {
            result.push_back(
                std::to_integer<std::uint8_t>(nal.reconstructedHeader));
        }

        for (std::size_t i = 0; i < nal.fragmentCount; ++i)
        {
            const auto& fragment =
                output.fragments[nal.firstFragment + i];

            for (const auto byte : fragment.bytes)
            {
                result.push_back(
                    std::to_integer<std::uint8_t>(byte));
            }
        }

        return result;
    }
}

TEST(Depacketizer, SingleNal)
{
    TestContext ctx;

    const auto id = ctx.addPacket(100,
        {0x65, 0xAA, 0xBB, 0xCC});

    const std::array slots{id};

    Frame frame(ctx.pool, slots, Timestamp);

    const auto status = ctx.depacketizer.depacketize(
        frame, ctx.pool, ctx.output);

    ASSERT_EQ(status, DepacketizeStatus::Success);

    EXPECT_EQ(ctx.output.codec, CodecId::H264);
    EXPECT_EQ(ctx.output.timestamp, Timestamp);
    ASSERT_EQ(ctx.output.nalCount, 1);

    EXPECT_EQ(collectNal(ctx.output, 0),
        (std::vector<std::uint8_t>{0x65, 0xAA, 0xBB, 0xCC}));
}

TEST(Depacketizer, StapA)
{
    TestContext ctx;

    const auto id = ctx.addPacket(100,
        {
            0x78,             // STAP-A
            0x00, 0x03,       // NAL size = 3
            0x67, 0x11, 0x22, // SPS
            0x00, 0x02,       // NAL size = 2
            0x68, 0x33        // PPS
        });

    const std::array slots{id};

    Frame frame(ctx.pool, slots, Timestamp);

    const auto status = ctx.depacketizer.depacketize(
        frame, ctx.pool, ctx.output);

    ASSERT_EQ(status, DepacketizeStatus::Success);
    ASSERT_EQ(ctx.output.nalCount, 2);

    EXPECT_EQ(
        collectNal(ctx.output, 0),
        (std::vector<std::uint8_t>{0x67, 0x11, 0x22}));

    EXPECT_EQ(collectNal(ctx.output, 1),
        (std::vector<std::uint8_t>{0x68, 0x33}));
}

TEST(Depacketizer, FuA)
{
    TestContext ctx;

    const auto id1 = ctx.addPacket(100,
        {0x7C, 0x85, 0xAA, 0xBB});

    const auto id2 = ctx.addPacket(101,
        {0x7C, 0x05, 0xCC, 0xDD});

    const auto id3 = ctx.addPacket(102,
        {0x7C, 0x45, 0xEE, 0xFF});

    const std::array slots{id1, id2, id3};

    Frame frame(ctx.pool, slots, Timestamp);

    const auto status = ctx.depacketizer.depacketize(
        frame, ctx.pool, ctx.output);

    ASSERT_EQ(status, DepacketizeStatus::Success);
    ASSERT_EQ(ctx.output.nalCount, 1);

    EXPECT_EQ(
        collectNal(ctx.output, 0),
        (std::vector<std::uint8_t>{
            0x65,
            0xAA, 0xBB,
            0xCC, 0xDD,
            0xEE, 0xFF
        }));
}

TEST(Depacketizer, FuAWithoutStart)
{
    TestContext ctx;

    const auto id = ctx.addPacket(
        100,
        {0x7C, 0x05, 0xAA});

    const std::array slots{id};

    Frame frame(ctx.pool, slots, Timestamp);

    const auto status = ctx.depacketizer.depacketize(
        frame, ctx.pool, ctx.output);

    EXPECT_EQ(status,DepacketizeStatus::InvalidCodecPayload);

    EXPECT_EQ(ctx.output.nalCount, 0);
    EXPECT_EQ(ctx.output.fragmentCount, 0);
    EXPECT_EQ(ctx.output.codec, CodecId::Unknown);
}

TEST(Depacketizer, TimestampMismatch)
{
    TestContext ctx;

    const auto id = ctx.addPacket(
        100,
        999999,
        std::array<std::uint8_t, 2>{0x65, 0xAA});

    const std::array slots{id};

    Frame frame(ctx.pool, slots, Timestamp);

    const auto status = ctx.depacketizer.depacketize(
        frame, ctx.pool, ctx.output);

    EXPECT_EQ(status, DepacketizeStatus::InvalidRtpPacket);
}

TEST(Depacketizer, FuAWithoutEnd)
{
    TestContext ctx;

    const auto id1 = ctx.addPacket(100,
        {0x7C, 0x85, 0xAA});

    const auto id2 = ctx.addPacket(101,
        {0x7C, 0x05, 0xBB});

    const std::array slots{id1, id2};

    Frame frame(ctx.pool, slots, Timestamp);

    const auto status = ctx.depacketizer.depacketize(
        frame, ctx.pool, ctx.output);

    EXPECT_EQ(status,DepacketizeStatus::InvalidCodecPayload);

    EXPECT_EQ(ctx.output.nalCount, 0);
}

TEST(Depacketizer, FrameHandleOwnsPackets)
{
    TestContext ctx;

    const auto initialAvailable = ctx.pool.available();

    const auto id = ctx.addPacket(
        100,{0x65, 0xAA});

    EXPECT_EQ(ctx.pool.available(),initialAvailable - 1);

    {
        const std::array slots{id};

        Frame frame(ctx.pool, slots, Timestamp);

        EXPECT_EQ(ctx.depacketizer.depacketize(frame, ctx.pool, ctx.output),
            DepacketizeStatus::Success);

        EXPECT_EQ(ctx.pool.available(), initialAvailable - 1);
    }

    EXPECT_EQ(ctx.pool.available(), initialAvailable);
}

TEST(Depacketizer, FuASequenceGap)
{
    TestContext ctx;

    const auto id1 = ctx.addPacket(
        100, {0x7C, 0x85, 0xAA});

    const auto id2 = ctx.addPacket(
        102, {0x7C, 0x45, 0xBB});

    const std::array slots{id1, id2};

    Frame frame(ctx.pool, slots, Timestamp);

    EXPECT_EQ(ctx.depacketizer.depacketize(frame, ctx.pool, ctx.output),
        DepacketizeStatus::InvalidCodecPayload);

    EXPECT_EQ(ctx.output.nalCount, 0);
}

TEST(H264DepacketizerTest, FuAHeaderMismatch)
{
    TestContext ctx;

    const auto id1 = ctx.addPacket(
        100, {0x7C, 0x85, 0xAA});

    // Original NAL type changed: 5 -> 1
    const auto id2 = ctx.addPacket(
        101, {0x7C, 0x41, 0xBB});

    const std::array slots{id1, id2};

    Frame frame(ctx.pool, slots, Timestamp);

    EXPECT_EQ(ctx.depacketizer.depacketize(frame, ctx.pool, ctx.output),
        DepacketizeStatus::InvalidCodecPayload);
}

TEST(H264DepacketizerTest, FuASequenceWraparound)
{
    TestContext ctx;

    const auto id1 = ctx.addPacket(
        65535, {0x7C, 0x85, 0xAA});

    const auto id2 = ctx.addPacket(
        0, {0x7C, 0x45, 0xBB});

    const std::array slots{id1, id2};

    Frame frame(ctx.pool, slots, Timestamp);

    ASSERT_EQ(ctx.depacketizer.depacketize(frame, ctx.pool, ctx.output),
        DepacketizeStatus::Success);

    EXPECT_EQ(collectNal(ctx.output, 0),
        (std::vector<std::uint8_t>{0x65, 0xAA, 0xBB}));
}

TEST(H264DepacketizerTest, ForbiddenBit)
{
    TestContext ctx;

    const auto id = ctx.addPacket(
        100, {0xE5, 0xAA});

    const std::array slots{id};

    Frame frame(ctx.pool, slots, Timestamp);

    EXPECT_EQ(ctx.depacketizer.depacketize(frame, ctx.pool, ctx.output),
        DepacketizeStatus::InvalidCodecPayload);
}

TEST(H264DepacketizerTest, InvalidStapALength)
{
    TestContext ctx;

    const auto id = ctx.addPacket(
        100,
        {
            0x78,
            0x00, 0x05,
            0x67, 0xAA
        });

    const std::array slots{id};

    Frame frame(ctx.pool, slots, Timestamp);

    EXPECT_EQ(ctx.depacketizer.depacketize(frame, ctx.pool, ctx.output),
        DepacketizeStatus::InvalidCodecPayload);
}

TEST(H264DepacketizerTest, FuAReservedBit)
{
    TestContext ctx;

    const auto id = ctx.addPacket(
        100, {0x7C, 0xA5, 0xAA});

    const std::array slots{id};

    Frame frame(ctx.pool, slots, Timestamp);

    EXPECT_EQ(ctx.depacketizer.depacketize(frame, ctx.pool, ctx.output),
        DepacketizeStatus::InvalidCodecPayload);
}