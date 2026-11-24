#pragma once

#include <span>
#include <cstdint>
#include <cstddef>

namespace realtimewebrtcstreamer
{
    struct RtpPacket
    {
        std::uint8_t version;
        bool paddingFlag;
        bool extensionFlag;
        std::uint8_t csrcCount;

        bool marker;
        std::uint8_t payloadType;

        std::uint16_t sequenceNumber;
        std::uint32_t timestamp;
        std::uint32_t ssrc;

        std::span<const std::byte> payload;
    };
}