#pragma once

#include <chrono>
#include <cstdint>

namespace realtimewebrtcstreamer 
{
    struct MissingPacket
    {
        std::uint16_t sequenceNumber;
        std::chrono::steady_clock::time_point detectedAt;
    };
}