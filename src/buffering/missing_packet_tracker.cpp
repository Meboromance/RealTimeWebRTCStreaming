#include "realtimewebrtc/buffering/missing_packet_tracker.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace realtimewebrtcstreamer
{
    MissingPacketTracker::MissingPacketTracker(
        std::size_t capacity,
        JitterBufferConfig config)
        : capacity_(capacity),
          config_(config)
    {
        if (capacity == 0)
            throw std::invalid_argument("Invalid MissingPacketTracker capacity");

        missingPackets_.reserve(capacity_);
    }

    void MissingPacketTracker::setHighestReceivedSequence(
        std::uint16_t sequence) noexcept
    {
        highestReceivedSequence_ = sequence;
    }

    void MissingPacketTracker::detectMissing(
        std::uint16_t receivedSequence,
        TimePoint now)
    {
        if (!highestReceivedSequence_)
            return;

        const auto distance = static_cast<std::uint16_t>(
            receivedSequence - *highestReceivedSequence_);

        if (distance == 0 || distance > capacity_)
            return;

        for (std::size_t i = 1; i < distance; ++i)
        {
            const auto sequence = static_cast<std::uint16_t>(
                *highestReceivedSequence_ + i);

            registerMissing(sequence, now);
        }

        highestReceivedSequence_ = receivedSequence;
    }

    void MissingPacketTracker::registerMissing(
        std::uint16_t sequence,
        TimePoint now)
    {
        if (missingPackets_.size() >= capacity_)
            return;

        if (findMissingPacket(sequence) != missingPackets_.end())
            return;

        missingPackets_.push_back(MissingPacket{
            .sequenceNumber = sequence,
            .detectedAt = now
        });
    }

    void MissingPacketTracker::resolveMissing(
        std::uint16_t sequence) noexcept
    {
        const auto it = findMissingPacket(sequence);

        if (it == missingPackets_.end())
            return;

        missingPackets_.erase(it);
    }

    std::vector<MissingPacket>::iterator
    MissingPacketTracker::findMissingPacket(
        std::uint16_t sequence) noexcept
    {
        return std::ranges::find(
            missingPackets_,
            sequence,
            &MissingPacket::sequenceNumber);
    }

    void MissingPacketTracker::pruneBefore(
        std::uint16_t oldStart,
        std::uint16_t newStart) noexcept
    {
        const auto nextFrameOffset = static_cast<std::uint16_t>(
            newStart - oldStart);

        std::erase_if(
            missingPackets_,
            [oldStart, nextFrameOffset](const MissingPacket& missing)
            {
                const auto missingOffset = static_cast<std::uint16_t>(
                    missing.sequenceNumber - oldStart);

                return missingOffset < nextFrameOffset;
            });
    }

    std::optional<MissingPacketTracker::TimePoint>
    MissingPacketTracker::nextDeadline() const noexcept
    {
        if (missingPackets_.empty())
            return std::nullopt;

        return missingPackets_.front().detectedAt
            + config_.maxReorderDelay;
    }

    bool MissingPacketTracker::isReorderWindowExceeded() const noexcept
    {
        if (missingPackets_.empty() || !highestReceivedSequence_)
            return false;

        for (const auto& packet : missingPackets_)
        {
            const auto distance = static_cast<std::uint16_t>(
                *highestReceivedSequence_ - packet.sequenceNumber);

            if (distance >= config_.reorderWindowPackets)
                return true;
        }

        return false;
    }

    void MissingPacketTracker::clearMissing() noexcept
    {
        missingPackets_.clear();
    }

    void MissingPacketTracker::reset() noexcept
    {
        clearMissing();
        highestReceivedSequence_.reset();
    }
}