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

TEST(RtpParserTest, ValidCSRC)
{
    using namespace realtimewebrtcstreamer;

    const std::array<std::byte, 24> datagram = {
        // Fixed RTP Header
        std::byte{0x82}, std::byte{0x60},
        std::byte{0x00}, std::byte{0x01},
        std::byte{0x00}, std::byte{0x00},
        std::byte{0x00}, std::byte{0x64},
        std::byte{0x11}, std::byte{0x22},
        std::byte{0x33}, std::byte{0x44},

        // CSRC #1
        std::byte{0xAA}, std::byte{0xBB},
        std::byte{0xCC}, std::byte{0xDD},

        // CSRC #2
        std::byte{0x11}, std::byte{0x22},
        std::byte{0x33}, std::byte{0x44},

        // Payload
        std::byte{0x65}, std::byte{0x88},
        std::byte{0x84}, std::byte{0x21}
    };

    const auto result = RtpParser::parse(datagram);

    ASSERT_TRUE(result.has_value());

    EXPECT_EQ(result->version, 2);
    EXPECT_EQ(result->csrcCount, 2);
    EXPECT_EQ(result->payloadType, 96);
    EXPECT_EQ(result->sequenceNumber, 1);
    EXPECT_EQ(result->timestamp, 100);
    EXPECT_EQ(result->ssrc, 0x11223344u);
    EXPECT_EQ(result->payload.size(), 4);
    EXPECT_EQ(result->payload.data(), datagram.data() + 20);
}

TEST(RtpParserTest, TruncatedCSRC)
{
    using namespace realtimewebrtcstreamer;

    std::array<std::byte, 16> datagram{};
    datagram[0] = std::byte{0x82};

    const auto result = RtpParser::parse(datagram);

    EXPECT_FALSE(result.has_value());
}


TEST(RtpParserTest, ValidExtension)
{
    using namespace realtimewebrtcstreamer;

    const std::array<std::byte, 28> datagram = {
        // RTP Header
        std::byte{0x90}, std::byte{0x60},
        std::byte{0x00}, std::byte{0x2A},
        std::byte{0x00}, std::byte{0x00},
        std::byte{0x03}, std::byte{0xE8},
        std::byte{0x11}, std::byte{0x22},
        std::byte{0x33}, std::byte{0x44},

        // Extension Header
        std::byte{0xBE}, std::byte{0xDE},
        std::byte{0x00}, std::byte{0x02},

        // Extension Data
        std::byte{0x01}, std::byte{0x02},
        std::byte{0x03}, std::byte{0x04},
        std::byte{0x05}, std::byte{0x06},
        std::byte{0x07}, std::byte{0x08},

        // Payload
        std::byte{0x65}, std::byte{0x88},
        std::byte{0x84}, std::byte{0x21}
    };

    const auto result = RtpParser::parse(datagram);

    ASSERT_TRUE(result.has_value());

    EXPECT_EQ(result->version, 2);
    EXPECT_TRUE(result->extensionFlag);
    EXPECT_EQ(result->sequenceNumber, 42);
    EXPECT_EQ(result->timestamp, 1000);
    EXPECT_EQ(result->payloadType, 96);

    EXPECT_EQ(result->payload.size(), 4);
    EXPECT_EQ(result->payload.data(), datagram.data() + 24);
}

TEST(RtpParserTest, TruncatedExtension)
{
    using namespace realtimewebrtcstreamer;

    std::array<std::byte, 16> datagram{};

    datagram[0] = std::byte{0x90};
    datagram[14] = std::byte{0x00};
    datagram[15] = std::byte{0x05};

    EXPECT_FALSE(RtpParser::parse(datagram).has_value());
}

TEST(RtpParserTest, MissingExtensionHeader)
{
    using namespace realtimewebrtcstreamer;

    std::array<std::byte, 12> datagram{};
    datagram[0] = std::byte{0x90};

    EXPECT_FALSE(RtpParser::parse(datagram).has_value());
}

TEST(RtpParserTest, ValidPadding)
{
    using namespace realtimewebrtcstreamer;

    const std::array<std::byte, 20> datagram = {
        // RTP Header, P = 1
        std::byte{0xA0}, std::byte{0x60},
        std::byte{0x00}, std::byte{0x01},
        std::byte{0x00}, std::byte{0x00},
        std::byte{0x00}, std::byte{0x64},
        std::byte{0x11}, std::byte{0x22},
        std::byte{0x33}, std::byte{0x44},

        // Payload: 5 bytes
        std::byte{0x65}, std::byte{0x88},
        std::byte{0x84}, std::byte{0x21},
        std::byte{0xAA},

        // Padding: 3 bytes
        std::byte{0x00}, std::byte{0x00},
        std::byte{0x03}
    };

    const auto result = RtpParser::parse(datagram);

    ASSERT_TRUE(result.has_value());

    EXPECT_TRUE(result->paddingFlag);
    EXPECT_EQ(result->payload.size(), 5);
    EXPECT_EQ(result->payload.data(), datagram.data() + 12);
    EXPECT_EQ(result->payload.back(), std::byte{0xAA});
}

TEST(RtpParserTest, ZeroPaddingSize)
{
    using namespace realtimewebrtcstreamer;

    std::array<std::byte, 16> datagram{};

    datagram[0] = std::byte{0xA0};
    datagram[15] = std::byte{0x00};

    EXPECT_FALSE(RtpParser::parse(datagram).has_value());
}

TEST(RtpParserTest, PaddingExceedsAvailableData)
{
    using namespace realtimewebrtcstreamer;

    std::array<std::byte, 16> datagram{};

    datagram[0] = std::byte{0xA0};
    datagram[15] = std::byte{0x10};

    EXPECT_FALSE(RtpParser::parse(datagram).has_value());
}

TEST(RtpParserTest, EmptyPayload)
{
    using namespace realtimewebrtcstreamer;

    std::array<std::byte, 12> datagram{};
    datagram[0] = std::byte{0x80};

    const auto result = RtpParser::parse(datagram);

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result->payload.empty());
}