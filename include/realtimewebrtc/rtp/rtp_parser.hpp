#pragma once

#include "realtimewebrtc/rtp/rtp_packet.hpp"

#include<optional>
#include <cstddef>
#include <span>

namespace realtimewebrtcstreamer
{
    class RtpParser
    {
        public: 
            [[nodiscard]]
            static std::optional<RtpPacket> parse(std::span<const std::byte> datagram);

            static std::uint32_t readU32BE(std::span<const std::byte> datagram, std::size_t offset);
            static std::uint16_t readU16BE(std::span<const std::byte> datagram, std::size_t offset);
    };
}