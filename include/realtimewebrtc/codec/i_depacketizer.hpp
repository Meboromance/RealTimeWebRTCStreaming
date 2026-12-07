#pragma once

#include "realtimewebrtc/codec/access_unit.hpp"
#include "realtimewebrtc/memory/packet_pool.hpp"
#include "realtimewebrtc/buffering/frame_handle.hpp"

#include <cstddef>
#include <cstdint>

namespace realtimewebrtcstreamer
{
    inline constexpr std::size_t MaxPacketsPerFrame = 20;

    enum class DepacketizeStatus : std::uint8_t
    {
        Success,
        InvalidRtpPacket,
        InvalidCodecPayload,
        CapacityExceeded
    };

    class IDepacketizer
    {
    public:
        virtual ~IDepacketizer() = default;

        [[nodiscard]]
        virtual CodecId codec() const noexcept = 0;

        [[nodiscard]]
        virtual DepacketizeStatus depacketize(const FrameHandle<MaxPacketsPerFrame>& frame,
            const PacketPool& pool,AccessUnit& output) const noexcept = 0;
    };
}