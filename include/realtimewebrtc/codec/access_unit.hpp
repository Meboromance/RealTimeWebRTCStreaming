#pragma once

#include "realtimewebrtc/codec/codec_id.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace realtimewebrtcstreamer
{
    inline constexpr std::size_t MaxNalUnits = 64;
    inline constexpr std::size_t MaxNalFragments = 32;

    struct NalFragment
    {
        std::span<const std::byte> bytes;
    };

    struct NalUnit
    {
        std::array<NalFragment, MaxNalFragments> fragments{};
        std::size_t fragmentCount = 0;

        std::byte reconstructedHeader{};
        bool hasReconstructedHeader = false;
    };

    struct AccessUnit
    {
        AccessUnit() = default;
        AccessUnit(const AccessUnit&) = delete;
        AccessUnit& operator=(const AccessUnit&) = delete;
        AccessUnit(AccessUnit&&) = delete;
        AccessUnit& operator=(AccessUnit&&) = delete;

        CodecId codec {};
        std::uint32_t timestamp = 0;

        std::array<NalUnit, MaxNalUnits> nalUnits{};
        std::size_t nalCount = 0;
    };
}