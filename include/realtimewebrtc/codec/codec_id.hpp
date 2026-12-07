#pragma once

#include <cstdint>

namespace realtimewebrtcstreamer
{
    enum class CodecId : std::uint8_t
    {
        Unknown,
        H264,
        H265
    };
}