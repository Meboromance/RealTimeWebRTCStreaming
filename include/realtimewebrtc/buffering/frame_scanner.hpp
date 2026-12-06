#pragma once

#include "realtimewebrtc/buffering/jitter_entry.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace realtimewebrtcstreamer::frame_scanner
{
    struct FrameScanResult
    {
        std::optional<std::uint32_t> currentTimestamp;
        std::optional<std::uint16_t> nextFrameStart;
    };


    using Entries = std::span<const std::optional<JitterEntry>>;

    [[nodiscard]]
    std::optional<std::uint16_t> findFrameEnd(Entries entries,
        std::uint16_t startSequence) noexcept;

    [[nodiscard]]
    bool isFrameComplete(Entries entries, 
        std::uint16_t startSequence, std::uint16_t endSequence) noexcept;

    [[nodiscard]]
    FrameScanResult findNextFrameStart(Entries entries, 
        std::uint16_t startSequence) noexcept;

    [[nodiscard]]
    std::uint16_t advanceContiguousSequence(Entries entries,
        std::uint16_t startSequence) noexcept;

}

