#include "realtimewebrtc/buffering/jitter_buffer.hpp"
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

    
    void JitterBuffer::push(JitterEntry ent)
    {
        if (!startupSynchronized_)
        {
            synchronize(ent);
            return;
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

        if (ent.marker)
            frameEndSequence_ = ent.sequenceNumber;

        if (frameEndSequence_ && nextMissingSequence_ && isFrameComplete() &&
            static_cast<std::uint16_t>(*frameEndSequence_ + 1) == *nextMissingSequence_)
        {
            deliverFrame();
        }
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

    void JitterBuffer::discardFrame(std::uint16_t currentSequence)
    {
        std::uint16_t seq = frameStartSequence_;
        auto timestamp = entries_[frameStartSequence_ % entries_.size()]->timestamp;
        while(static_cast<std::int16_t>(currentSequence - seq) > 0)
        {
            const std::size_t idx = seq % entries_.size();
            if (entries_[idx].has_value() && entries_[idx]->timestamp == timestamp)
            {
                pool_.release(entries_[idx]->id);
                entries_[idx].reset();
            }
            seq = static_cast<std::uint16_t>(seq + 1);
        }
    }

    void JitterBuffer::extractFrameSlots()
    {
        frameSlots_.clear();
        std::uint16_t seq = frameStartSequence_;
        while (static_cast<std::int16_t>(frameEndSequence_.value() - seq) >= 0)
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

    bool JitterBuffer::isFrameComplete() const noexcept
    {
        if (!frameEndSequence_)
            return false;

        const auto startIndex =
            frameStartSequence_ % entries_.size();

        if (!entries_[startIndex])
            return false;

        const auto timestamp = entries_[startIndex]->timestamp;
        std::uint16_t seq = frameStartSequence_;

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

            if (seq == *frameEndSequence_)
                return true;

            seq = static_cast<std::uint16_t>(seq + 1);
        }
    }

    void JitterBuffer::setFrameCallback(JitterBuffer::FrameCallback callback)
    {
        onFrameReady_ = std::move(callback);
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
        frameEndSequence_.reset();
        highestReceivedSequence_.reset();

        frameStartSequence_ = 0;
        startupSynchronized_ = false;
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
            
        if (distance >= entries_.size())
        {
            pool_.release(entry.id);
            return false;
        }

        const std::size_t index = entry.sequenceNumber % entries_.size();
        if (entries_[index].has_value())
        {
            pool_.release(entry.id);
            return false;
        }
        entries_[index] = entry;
        return true;
    }

    void JitterBuffer::deliverFrame()
    {
        const auto endIndex = *frameEndSequence_ % entries_.size();
        const auto timestamp = entries_[endIndex]->timestamp;

        extractFrameSlots();

        FrameHandle<MaxPacketsPerFrame> frame(pool_, frameSlots_, timestamp);
        
        frameStartSequence_ = static_cast<std::uint16_t>(*frameEndSequence_ + 1);
        frameEndSequence_.reset();

        if (onFrameReady_)
            onFrameReady_(std::move(frame));
    }
}

