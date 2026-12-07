#pragma once

#include "realtimewebrtc/codec/i_depacketizer.hpp"

namespace realtimewebrtcstreamer
{
    struct FuState
    {
        bool inProgress = false;
        std::uint16_t lastSequence = 0;
        std::uint8_t nalHeader = 0;
    };

    class H264Depacketizer final : public IDepacketizer
    {
        public:
            [[nodiscard]]
            CodecId codec() const noexcept override
            {
                return CodecId::H264;
            }

            [[nodiscard]]
            DepacketizeStatus depacketize(const FrameHandle<MaxPacketsPerFrame>& frame,
                const PacketPool& pool, AccessUnit& output) const noexcept override;

        private:
            static DepacketizeStatus parseSingleNal(
                std::span<const std::byte> payload,AccessUnit& output) noexcept;

            static DepacketizeStatus parseStapA(
                std::span<const std::byte> payload,AccessUnit& output) noexcept;

            static DepacketizeStatus parseFuA(std::span<const std::byte> payload,
                std::uint16_t sequence, AccessUnit& output, FuState& state) noexcept;
    };
}