#include "realtimewebrtc/codec/h264_depacketizer.hpp"
#include "realtimewebrtc/rtp/rtp_parser.hpp"

namespace realtimewebrtcstreamer
{
    DepacketizeStatus H264Depacketizer::depacketize(const FrameHandle<MaxPacketsPerFrame>& frame,
        const PacketPool& pool,AccessUnit& output) const noexcept
    {
        output.nalCount = 0;
        output.codec = CodecId::Unknown;
        output.timestamp = 0;

        if (frame.slots().empty())
            return DepacketizeStatus::InvalidCodecPayload;

        for (const auto slotId : frame.slots())
        {
            const auto datagram = pool.getPacket(slotId);

            const auto parsed = RtpParser::parse(datagram);

            if (!parsed)
                return DepacketizeStatus::InvalidRtpPacket;

            const auto payload = parsed->payload;

            if (payload.empty())
                return DepacketizeStatus::InvalidCodecPayload;

            const auto nalHeader =
                std::to_integer<std::uint8_t>(payload[0]);

            const auto nalType = nalHeader & 0x1F;

            if (nalType >= 1 && nalType <= 23)
            {
                if (output.nalCount >= MaxNalUnits)
                    return DepacketizeStatus::CapacityExceeded;

                auto& nal = output.nalUnits[output.nalCount];

                nal.fragmentCount = 1;
                nal.hasReconstructedHeader = false;
                nal.fragments[0].bytes = payload;

                ++output.nalCount;
            }
            else
            {
                return DepacketizeStatus::InvalidCodecPayload;
            }
        }

        output.codec = CodecId::H264;
        output.timestamp = frame.getTimestamp();

        return DepacketizeStatus::Success;
    }
}