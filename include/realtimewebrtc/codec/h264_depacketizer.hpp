#pragma once

#include "realtimewebrtc/codec/i_depacketizer.hpp"

namespace realtimewebrtcstreamer
{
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
    };
}