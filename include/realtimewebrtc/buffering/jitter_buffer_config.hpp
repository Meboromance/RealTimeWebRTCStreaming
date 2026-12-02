#pragma once

#include <cstddef>
#include <chrono>

namespace realtimewebrtcstreamer {
    struct JitterBufferConfig
    {
        std::size_t reorderWindowPackets {5};
        std::chrono::milliseconds maxReorederDelay {5};
    };
}