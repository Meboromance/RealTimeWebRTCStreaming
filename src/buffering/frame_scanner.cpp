#include "realtimewebrtc/buffering/frame_scanner.hpp"

namespace realtimewebrtcstreamer::frame_scanner
{
    std::optional<std::uint16_t> findFrameEnd(Entries entries,
        std::uint16_t startSequence) noexcept
    {
        std::optional<std::uint32_t> frameTimestamp;

        for (std::size_t offset = 0; offset < entries.size(); ++offset)
        {
            const auto sequence = static_cast<std::uint16_t>(
                startSequence + offset);

            const auto index = sequence % entries.size();
            const auto& packet = entries[index];

            if (!packet.has_value())
                continue;

            if (!frameTimestamp.has_value())
                frameTimestamp = packet->timestamp;

            if (packet->timestamp != *frameTimestamp)
                return std::nullopt;

            if (packet->marker)
                return sequence;
        }

        return std::nullopt;
    }

    bool isFrameComplete(Entries entries, 
        std::uint16_t startSequence, std::uint16_t endSequence) noexcept
    {
        const auto startIndex =
            startSequence % entries.size();

        if (!entries[startIndex])
            return false;

        const auto timestamp = entries[startIndex]->timestamp;
        std::uint16_t seq = startSequence;

        const auto distance = static_cast<std::uint16_t>(
            endSequence - startSequence);

        if (distance >= entries.size())
            return false;

        while (true)
        {
            const auto index = seq % entries.size();
            const auto& entry = entries[index];

            if (!entry ||
                entry->sequenceNumber != seq ||
                entry->timestamp != timestamp)
            {
                return false;
            }

            if (seq == endSequence)
                return true;

            seq = static_cast<std::uint16_t>(seq + 1);
        }
    }

    FrameScanResult findNextFrameStart(Entries entries, 
        std::uint16_t startSequence) noexcept
    {
        FrameScanResult result {};

        for (std::size_t offset = 0; offset < entries.size(); ++offset)
        {
            const auto sequence = static_cast<std::uint16_t>(
                startSequence + offset);

            const auto index = sequence % entries.size();
            const auto& packet = entries[index];

            if (!packet)
                continue;

            if (!result.currentTimestamp)
            {
                result.currentTimestamp = packet->timestamp;
                continue;
            }

            if (packet->timestamp != *result.currentTimestamp)
            {
                result.nextFrameStart = sequence;
                break;
            }
        }

        return result;
    }

    std::uint16_t advanceContiguousSequence(
        Entries entries, std::uint16_t startSequence) noexcept
    {
        std::uint16_t sequence = startSequence;

        for (std::size_t i = 0; i < entries.size(); ++i)
        {
            const auto index = sequence % entries.size();

            if (!entries[index] ||
                entries[index]->sequenceNumber != sequence)
            {
                return sequence;
            }

            sequence = static_cast<std::uint16_t>(sequence + 1);
        }

        return sequence;
    }
}