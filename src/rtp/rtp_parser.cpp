#include "realtimewebrtc/rtp/rtp_parser.hpp"

#include <cstddef>
#include <optional>
#include <span>

std::optional<realtimewebrtcstreamer::RtpPacket> 
    realtimewebrtcstreamer::RtpParser::parse(std::span<const std::byte> datagram)
{
    if (datagram.size_bytes() < 12)
        return std::nullopt;

    RtpPacket packet {};
    const uint8_t t1 = std::to_integer<std::uint8_t>(datagram[0]);

    packet.version       = (t1 >> 6) & 0x03;
    packet.paddingFlag   = ((t1 >> 5) & 0x01) != 0;
    packet.extensionFlag = ((t1 >> 4) & 0x01) != 0;
    packet.csrcCount     = t1 & 0x0F;

    std::size_t headerSize = 12 + packet.csrcCount * 4;

    if (datagram.size_bytes() < headerSize)
        return std::nullopt;

    if (packet.version != 2)
        return std::nullopt;

    const uint8_t t2 = std::to_integer<std::uint8_t>(datagram[1]);

    packet.marker = (t2 >> 7) & 0x01;
    packet.payloadType = t2 & 0x7F;

    packet.sequenceNumber = readU16BE(datagram, 2);
    packet.timestamp = readU32BE(datagram, 4);
    packet.ssrc = readU32BE(datagram, 8);

    if (packet.extensionFlag == 1)
    {
        if (datagram.size_bytes() - headerSize < 4)
            return std::nullopt;

        const std::uint16_t extensionLength = readU16BE(datagram, headerSize + 2);
        const std::size_t extensionSize = 4 + static_cast<std::size_t>(extensionLength) * 4;

        if (extensionSize > datagram.size_bytes() - headerSize)
            return std::nullopt;

        headerSize += extensionSize;
    }

    if (datagram.size_bytes() < headerSize)
        return std::nullopt;

    std::size_t payloadSize = datagram.size_bytes() - headerSize;

    if (packet.paddingFlag)
    {
        if (payloadSize == 0)
            return std::nullopt;

        const std::size_t padding =
            std::to_integer<std::uint8_t>(datagram.back());

        if (padding == 0 || padding > payloadSize)
            return std::nullopt;

        payloadSize -= padding;
    }

    packet.payload = datagram.subspan(headerSize, payloadSize);

    return packet;
}

std::uint16_t realtimewebrtcstreamer::RtpParser::readU16BE(
    std::span<const std::byte> datagram, std::size_t offset)
{
    const uint8_t t3 = std::to_integer<std::uint8_t>(datagram[offset]);
    const uint8_t t4 = std::to_integer<std::uint8_t>(datagram[offset+1]);

    return (static_cast<std::uint16_t>(t3) << 8) | static_cast<std::uint16_t>(t4);
}

std::uint32_t realtimewebrtcstreamer::RtpParser::readU32BE(
    std::span<const std::byte> datagram, std::size_t offset)
{
    return 
        (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(datagram[offset])) << 24) |
        (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(datagram[offset + 1])) << 16) |
        (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(datagram[offset + 2])) << 8) |
         static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(datagram[offset + 3]));
}