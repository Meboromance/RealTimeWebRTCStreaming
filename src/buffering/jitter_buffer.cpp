#include "realtimewebrtc/buffering/jitter_buffer.hpp"
#include "realtimewebrtc/buffering/JitterBufferStats.hpp"
#include "realtimewebrtc/buffering/frame_handle.hpp"
#include "realtimewebrtc/buffering/jitter_buffer_config.hpp"
#include "realtimewebrtc/buffering/jitter_entry.hpp"
#include "realtimewebrtc/buffering/missing_packet.hpp"
#include "realtimewebrtc/memory/packet_pool.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include <algorithm>

namespace realtimewebrtcstreamer 
{
    JitterBuffer::JitterBuffer(std::size_t capacity, PacketPool& pool, JitterBufferConfig config):
        entries_(capacity),
        pool_(pool),
        config_(config)
    {
        if (capacity == 0 || capacity > MaxPacketsPerFrame)
            throw std::invalid_argument("Invalid JitterBuffer capacity");
        frameSlots_.reserve(capacity);
        missingPackets_.reserve(capacity);
    }

    JitterBuffer::~JitterBuffer() noexcept
    {
        reset();
    }

    void JitterBuffer::reset() noexcept
    {
        for (auto& slots : entries_)
        {
            if (slots.has_value())
            {
                pool_.release(slots->id);
                slots.reset();
            }    
        }
        frameSlots_.clear();
        missingPackets_.clear();

        nextMissingSequence_.reset();
        highestReceivedSequence_.reset();
        discardingTimestamp_.reset();

        frameStartSequence_ = 0;
        startupSynchronized_ = false;
        awaitingNextFrame_ = false;

        stats_ = {};
    }

    void JitterBuffer::setFrameCallback(JitterBuffer::FrameCallback callback)
    {
        onFrameReady_ = std::move(callback);
    }
    
    void JitterBuffer::push(JitterEntry ent)
    {
        stats_.receivedPackets++;

        if (!startupSynchronized_)
        {
            synchronize(ent);
            return;
        }

        if (awaitingNextFrame_)
        {
            if (discardingTimestamp_ == ent.timestamp)
            {
                stats_.droppedPackets++;
                pool_.release(ent.id);
                return;
            }

            frameStartSequence_ = ent.sequenceNumber;
            nextMissingSequence_ = ent.sequenceNumber;
            highestReceivedSequence_ =
                static_cast<std::uint16_t>(ent.sequenceNumber - 1);

            awaitingNextFrame_ = false;
        }

        if (!acceptPacket(ent))
            return;

        const auto now = std::chrono::steady_clock::now();
        detectMissing(ent.sequenceNumber, now);
        resolveMissing(ent.sequenceNumber);

        if (ent.sequenceNumber == nextMissingSequence_)
        {
            advanceContiguousSequence();
        }

        processFrames(now);
    }

    void JitterBuffer::advanceContiguousSequence() noexcept
    {
        for (std::size_t i = 0; i < entries_.size(); ++i)
        {
            const auto seq = nextMissingSequence_.value();
            const auto index = seq % entries_.size();

            if (!entries_[index] ||
                entries_[index]->sequenceNumber != seq)
            {
                return;
            }

            nextMissingSequence_ = static_cast<std::uint16_t>(seq + 1);
        }
    }

    void JitterBuffer::discardFrame(std::uint32_t timestamp)
    {
        discardingTimestamp_ = timestamp;

        for (auto& packet: entries_)
        {
            if(packet.has_value())
            {
                if (packet->timestamp == timestamp)
                {
                    stats_.droppedPackets++;
                    pool_.release(packet->id);
                    packet.reset();
                }
            }
        }

        const auto oldStart = frameStartSequence_;

        for (std::size_t offset = 0; offset < entries_.size(); ++offset)
        {
            const auto sequence = static_cast<std::uint16_t>(oldStart + offset);

            const auto index = sequence % entries_.size();
            const auto& packet = entries_[index];

            if (!packet)
                continue;

            frameStartSequence_ = sequence;
            nextMissingSequence_ = sequence;
            awaitingNextFrame_ = false;
            advanceContiguousSequence();

            std::erase_if(missingPackets_, [oldStart, sequence](const MissingPacket& missing)
            {
                const auto missingOffset = static_cast<std::uint16_t>(
                    missing.sequenceNumber - oldStart);

                const auto nextFrameOffset = static_cast<std::uint16_t>(
                    sequence - oldStart);

                return missingOffset < nextFrameOffset;
            });

            return;
        }
        awaitingNextFrame_ = true;
        nextMissingSequence_.reset();
        missingPackets_.clear();
    }

    void JitterBuffer::extractFrameSlots(std::uint16_t startSequence, std::uint16_t endSequence)
    {
        frameSlots_.clear();
        std::uint16_t seq = startSequence;
        while (static_cast<std::int16_t>(endSequence - seq) >= 0)
        {
            const std::size_t idx = seq % entries_.size();
            if (entries_[idx] && entries_[idx]->sequenceNumber == seq)
            {
                frameSlots_.push_back(entries_[idx]->id);
                entries_[idx].reset();
            }
            seq = static_cast<std::uint16_t>(seq + 1);
        }
    }

    bool JitterBuffer::isFrameComplete(std::uint16_t startSequence, std::uint16_t endSequence) const noexcept
    {
        const auto startIndex =
            startSequence % entries_.size();

        if (!entries_[startIndex])
            return false;

        const auto timestamp = entries_[startIndex]->timestamp;
        std::uint16_t seq = startSequence;

        while (true)
        {
            const auto index = seq % entries_.size();
            const auto& entry = entries_[index];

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

    void JitterBuffer::registerMissing(std::uint16_t sequence,
        std::chrono::steady_clock::time_point now)
    {
        if (missingPackets_.size() >= entries_.size())
            return;

        auto it = findMissingPacket(sequence);

        if (it != missingPackets_.end())
        {
            return;
        }

        MissingPacket packet{
            .sequenceNumber = sequence,
            .detectedAt = now
        };

        missingPackets_.push_back(packet);
    }

    void JitterBuffer::resolveMissing(std::uint16_t sequence)
    {
        auto it = findMissingPacket(sequence);

        if (it == missingPackets_.end())
        {
            return;
        }

        missingPackets_.erase(it);
    }

    std::optional<std::chrono::steady_clock::time_point> JitterBuffer::nextDeadline() const noexcept
    {
        if (missingPackets_.size() == 0)
            return std::nullopt;

        MissingPacket packet = missingPackets_.back();

        for (auto& t : missingPackets_)
        {
            if (packet.detectedAt > t.detectedAt)
                packet = t;
        }

        return packet.detectedAt + config_.maxReorderDelay;
    }

    std::vector<MissingPacket>::iterator JitterBuffer::findMissingPacket(uint16_t sequence)
    {
        return std::ranges::find(missingPackets_, sequence,
            &MissingPacket::sequenceNumber);
    }    

    void JitterBuffer::detectMissing(std::uint16_t receivedSequence,
        std::chrono::steady_clock::time_point now)
    {
        if (!highestReceivedSequence_.has_value())   
            return;

        const auto distance = static_cast<std::uint16_t>(
            receivedSequence - *highestReceivedSequence_);

        if (distance == 0 || distance > entries_.size())
            return;

        for (uint16_t i = 1; i < distance; i++)
        {
            uint16_t seq = *highestReceivedSequence_ + i;
            registerMissing(seq, now);
        }

        highestReceivedSequence_ = receivedSequence;
    }       

    void JitterBuffer::synchronize(JitterEntry entry)
    {
        pool_.release(entry.id);
        stats_.droppedPackets++;

        if (entry.marker)
        {
            startupSynchronized_ = true;
            const auto nextSequence = static_cast<std::uint16_t>
                (entry.sequenceNumber + 1);
            frameStartSequence_ = nextSequence;
            nextMissingSequence_ = nextSequence;
            highestReceivedSequence_ = entry.sequenceNumber;
        }
    }

    bool JitterBuffer::acceptPacket(JitterEntry entry)
    {
        const auto distance = static_cast<std::uint16_t>(
            entry.sequenceNumber - frameStartSequence_);
            
        if (distance >= entries_.size() || discardingTimestamp_ == entry.timestamp)
        {
            stats_.droppedPackets++;
            pool_.release(entry.id);
            return false;
        }

        const std::size_t index = entry.sequenceNumber % entries_.size();
        if (entries_[index].has_value())
        {
            stats_.droppedPackets++;
            pool_.release(entry.id);
            return false;
        }
        entries_[index] = entry;
        return true;
    }

    void JitterBuffer::deliverFrame(std::uint16_t startSequence, std::uint16_t endSequence)
    {
        const auto endIndex = endSequence % entries_.size();
        const auto timestamp = entries_[endIndex]->timestamp;

        extractFrameSlots(startSequence, endSequence);

        FrameHandle<MaxPacketsPerFrame> frame(pool_, frameSlots_, timestamp);
        
        frameStartSequence_ = static_cast<std::uint16_t>(endSequence + 1);

        stats_.deliveredFrames++;

        if (onFrameReady_)
            onFrameReady_(std::move(frame));
    }

    std::optional<std::uint16_t> JitterBuffer::findFrameEnd(std::uint16_t startSequence) const noexcept
    {
        std::optional<std::uint32_t> frameTimestamp;

        for (std::size_t offset = 0; offset < entries_.size(); ++offset)
        {
            const auto sequence = static_cast<std::uint16_t>(
                startSequence + offset);

            const auto index = sequence % entries_.size();
            const auto& packet = entries_[index];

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

    void JitterBuffer::processFrames(std::chrono::steady_clock::time_point now)
    {
        const auto endSequence = findFrameEnd(frameStartSequence_);

        if(endSequence && nextMissingSequence_ && 
            isFrameComplete(frameStartSequence_, *endSequence)
            && static_cast<uint16_t>(*endSequence + 1) == *nextMissingSequence_)
        {
            deliverFrame(frameStartSequence_, *endSequence);
            
            return;
        }

        std::optional<std::uint16_t> nextFrameStart;
        std::optional<std::uint32_t> currentTimestamp;

        for (std::size_t offset = 0; offset < entries_.size(); ++offset)
        {
            const auto sequence = static_cast<std::uint16_t>(
                frameStartSequence_ + offset);

            const auto index = sequence % entries_.size();
            const auto& packet = entries_[index];

            if (!packet)
                continue;

            if (!currentTimestamp)
            {
                currentTimestamp = packet->timestamp;
                continue;
            }

            if (packet->timestamp != *currentTimestamp)
            {
                nextFrameStart = sequence;
                break;
            }
        }

        if (nextFrameStart)
        {
            auto nextFrameEnd = findFrameEnd(*nextFrameStart);
            if (nextFrameEnd && isFrameComplete(*nextFrameStart,
                *nextFrameEnd))
            {
                stats_.droppedFramesNewerFrame++;
                discardFrame(*currentTimestamp);
                deliverFrame(*nextFrameStart, *nextFrameEnd);
                
                return;
            }
        }

        if (isReorderWindowExceeded() && currentTimestamp)
        {
            stats_.droppedFramesWindow++;
            discardFrame(*currentTimestamp);
            return;
        }

        if (currentTimestamp)
        {
            const auto deadline = nextDeadline();

            if (deadline && now >= *deadline)
            {
                stats_.droppedFramesTimeout++;
                discardFrame(*currentTimestamp);
                return;
            }
        }
    }

    bool JitterBuffer::isReorderWindowExceeded() const noexcept
    {
        if (missingPackets_.empty())
            return false;

        if (!highestReceivedSequence_)
            return false;

        for (auto& packet: missingPackets_)
        {
            auto sequence = packet.sequenceNumber;
            const auto distance = static_cast<std::uint16_t>
                (*highestReceivedSequence_ - sequence);

            if (distance >= config_.reorderWindowPackets)
                return true;
        }

        return false;
    }

    void JitterBuffer::expire(std::chrono::steady_clock::time_point now)
    {
        processFrames(now);
    }

    JitterBufferStats JitterBuffer::stats() const noexcept
    {
        return stats_;
    }
}

