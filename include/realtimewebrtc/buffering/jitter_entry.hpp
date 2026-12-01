#pragma once

#include "realtimewebrtc/memory/packet_pool.hpp"

#include <cstdint>

namespace realtimewebrtcstreamer
{
    enum struct JitterSlotStatus
    {
        WAITING,
        PROCESSING
    };

    struct JitterEntry
    {
        JitterSlotStatus status;
        std::uint16_t sequenceNum;
        PacketPool::SlotId id;
    };
}