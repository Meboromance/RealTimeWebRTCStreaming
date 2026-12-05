#pragma once

#include "realtimewebrtc/memory/packet_pool.hpp"

#include <cstdint>

namespace realtimewebrtcstreamer
{
    struct JitterEntry
    {
        PacketPool::SlotId id;
        std::uint16_t sequenceNumber;
        std::uint32_t timestamp;
        bool marker;
    };
}