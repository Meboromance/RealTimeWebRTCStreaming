#pragma once

#include <cstdint>
namespace realtimewebrtcstreamer 
{
    struct JitterBufferStats
    {
        std::uint64_t receivedPackets {0};
        std::uint64_t droppedPackets {0};
        std::uint64_t deliveredFrames {0};

        std::uint64_t droppedFramesTimeout {0};
        std::uint64_t droppedFramesWindow {0};
        std::uint64_t droppedFramesNewerFrame {0};
    };
}