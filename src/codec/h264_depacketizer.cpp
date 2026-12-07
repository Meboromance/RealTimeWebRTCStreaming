#include "realtimewebrtc/codec/h264_depacketizer.hpp"
#include "realtimewebrtc/rtp/rtp_parser.hpp"

#include <cstdint>
#include <cstddef>

namespace realtimewebrtcstreamer
{
    namespace
    {
        constexpr std::uint8_t NalTypeMask = 0x1F;
        constexpr std::uint8_t FuStartBit = 0x80;
        constexpr std::uint8_t FuEndBit = 0x40;

        constexpr std::uint8_t StapAType = 24;
        constexpr std::uint8_t FuAType = 28;

        std::uint8_t readByte(std::byte value) noexcept
        {
            return std::to_integer<std::uint8_t>(value);
        }
    }

    DepacketizeStatus H264Depacketizer::parseSingleNal(
        std::span<const std::byte> payload,AccessUnit& output) noexcept
    {
        if (output.nalCount >= MaxNalUnits ||
            output.fragmentCount >= MaxNalFragments)
        {
            return DepacketizeStatus::CapacityExceeded;
        }

        auto& nal = output.nalUnits[output.nalCount++];

        nal.firstFragment = output.fragmentCount;
        nal.fragmentCount = 1;
        nal.hasReconstructedHeader = false;

        output.fragments[output.fragmentCount++].bytes = payload;

        return DepacketizeStatus::Success;
    }

    DepacketizeStatus H264Depacketizer::parseStapA(
        std::span<const std::byte> payload,AccessUnit& output) noexcept
    {
        std::size_t offset = 1;

        if (payload.size() <= 1)
            return DepacketizeStatus::InvalidCodecPayload;

        while (offset < payload.size())
        {
            if (payload.size() - offset < 2)
                return DepacketizeStatus::InvalidCodecPayload;

            const auto nalSize =
                (static_cast<std::uint16_t>(readByte(payload[offset])) << 8) |
                readByte(payload[offset + 1]);

            offset += 2;

            if (nalSize == 0 || nalSize > payload.size() - offset)
                return DepacketizeStatus::InvalidCodecPayload;

            const auto nalPayload = payload.subspan(offset, nalSize);

            const auto nalType = readByte(nalPayload[0]) & NalTypeMask;

            if (nalType < 1 || nalType > 23)
                return DepacketizeStatus::InvalidCodecPayload;

            const auto status = parseSingleNal(nalPayload, output);

            if (status != DepacketizeStatus::Success)
                return status;

            offset += nalSize;
        }

        return DepacketizeStatus::Success;
    }

    DepacketizeStatus H264Depacketizer::parseFuA(std::span<const std::byte> payload,
        AccessUnit& output,bool& fuInProgress) noexcept
    {
        if (payload.size() < 3)
            return DepacketizeStatus::InvalidCodecPayload;

        const auto indicator = readByte(payload[0]);
        const auto header = readByte(payload[1]);

        const bool start = (header & FuStartBit) != 0;
        const bool end = (header & FuEndBit) != 0;

        const auto originalNalType = header & NalTypeMask;

        if (originalNalType == 0 || originalNalType >= 24 || (start && end))
            return DepacketizeStatus::InvalidCodecPayload;

        if (output.fragmentCount >= MaxNalFragments)
            return DepacketizeStatus::CapacityExceeded;

        const auto fragmentPayload = payload.subspan(2);

        if (start)
        {
            if (fuInProgress || output.nalCount >= MaxNalUnits)
                return DepacketizeStatus::InvalidCodecPayload;

            auto& nal = output.nalUnits[output.nalCount++];

            nal.firstFragment = output.fragmentCount;
            nal.fragmentCount = 0;

            nal.reconstructedHeader = std::byte{
                static_cast<std::uint8_t>(
                    (indicator & 0xE0) | originalNalType)
            };

            nal.hasReconstructedHeader = true;

            fuInProgress = true;
        }
        else if (!fuInProgress)
        {
            return DepacketizeStatus::InvalidCodecPayload;
        }

        auto& nal = output.nalUnits[output.nalCount - 1];

        output.fragments[output.fragmentCount++].bytes = fragmentPayload;
        ++nal.fragmentCount;

        if (end)
            fuInProgress = false;

        return DepacketizeStatus::Success;
    }

    DepacketizeStatus H264Depacketizer::depacketize(const FrameHandle<MaxPacketsPerFrame>& frame,
        const PacketPool& pool,AccessUnit& output) const noexcept
    {
        output.codec = CodecId::Unknown;
        output.timestamp = 0;
        output.nalCount = 0;
        output.fragmentCount = 0;

        const auto fail = [&output](DepacketizeStatus status) noexcept
        {
            output.codec = CodecId::Unknown;
            output.timestamp = 0;
            output.nalCount = 0;
            output.fragmentCount = 0;
            return status;
        };

        if (frame.slots().empty())
            return fail(DepacketizeStatus::InvalidCodecPayload);

        bool fuInProgress = false;

        for (const auto slotId : frame.slots())
        {
            const auto parsed = RtpParser::parse(pool.getPacket(slotId));

            if (!parsed)
                return fail(DepacketizeStatus::InvalidRtpPacket);

            if (parsed->timestamp != frame.getTimestamp())
                return fail(DepacketizeStatus::InvalidRtpPacket);

            const auto payload = parsed->payload;

            if (payload.empty())
                return fail(DepacketizeStatus::InvalidCodecPayload);

            const auto nalType = readByte(payload[0]) & NalTypeMask;

            DepacketizeStatus status;

            if (nalType >= 1 && nalType <= 23)
            {
                if (fuInProgress)
                    return fail(DepacketizeStatus::InvalidCodecPayload);

                status = parseSingleNal(payload, output);
            }
            else if (nalType == StapAType)
            {
                if (fuInProgress)
                    return fail(DepacketizeStatus::InvalidCodecPayload);

                status = parseStapA(payload, output);
            }
            else if (nalType == FuAType)
            {
                status = parseFuA(payload, output, fuInProgress);
            }
            else
            {
                return fail(DepacketizeStatus::InvalidCodecPayload);
            }

            if (status != DepacketizeStatus::Success)
                return fail(status);
        }

        if (fuInProgress)
            return fail(DepacketizeStatus::InvalidCodecPayload);

        output.codec = CodecId::H264;
        output.timestamp = frame.getTimestamp();

        return DepacketizeStatus::Success;
    }
}