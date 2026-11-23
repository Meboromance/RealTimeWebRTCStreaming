#include "realtimewebrtc/rtp/rtp_parser.hpp"

#include <gtest/gtest.h>
#include <array>
#include <cstddef>
#include <cstdint>

TEST(RtpParserTest, ValidBasicPacket)
{
    using namespace realtimewebrtcstreamer;

    const std::array<std::byte, 16> datagram = {
        std::byte{0x80}, std::byte{0xE0},
        std::byte{0x01}, std::byte{0x2C},

        std::byte{0x12}, std::byte{0x34},
        std::byte{0x56}, std::byte{0x78},

        std::byte{0x11}, std::byte{0x22},
        std::byte{0x33}, std::byte{0x44},

        std::byte{0x65}, std::byte{0x88},
        std::byte{0x84}, std::byte{0x21}
    };

    const auto result = RtpParser::parse(datagram);

    ASSERT_TRUE(result.has_value());

    EXPECT_EQ(result->version, 2);
    EXPECT_FALSE(result->paddingFlag);
    EXPECT_FALSE(result->extensionFlag);
    EXPECT_EQ(result->csrcCount, 0);

    EXPECT_TRUE(result->marker);
    EXPECT_EQ(result->payloadType, 96);

    EXPECT_EQ(result->sequenceNumber, 300);
    EXPECT_EQ(result->timestamp, 0x12345678u);
    EXPECT_EQ(result->ssrc, 0x11223344u);

    EXPECT_EQ(result->payload.size(), 4);
    EXPECT_EQ(result->payload.data(), datagram.data() + 12);
}

TEST(RtpParserTest, InvalidVersion)
{
    using namespace realtimewebrtcstreamer;

    std::array<std::byte, 12> datagram{};
    datagram[0] = std::byte{0x40};

    const auto result = RtpParser::parse(datagram);

    EXPECT_FALSE(result.has_value());
}

TEST(RtpParserTest, TruncatedHeader)
{
    using namespace realtimewebrtcstreamer;

    std::array<std::byte, 11> datagram{};

    const auto result = RtpParser::parse(datagram);

    EXPECT_FALSE(result.has_value());
}