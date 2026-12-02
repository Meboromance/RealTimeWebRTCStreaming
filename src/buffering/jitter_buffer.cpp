#include "realtimewebrtc/buffering/jitter_buffer.hpp"
#include "realtimewebrtc/buffering/frame_handle.hpp"
#include "realtimewebrtc/buffering/jitter_entry.hpp"
#include "realtimewebrtc/memory/packet_pool.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace realtimewebrtcstreamer 
{
    JitterBuffer::JitterBuffer(std::size_t capacity, PacketPool& pool):
        entries_(capacity),
        pool_(pool)
    {
        if (capacity == 0 || capacity > MaxPacketsPerFrame)
            throw std::invalid_argument("Invalid JitterBuffer capacity");
        frameSlots_.reserve(capacity);
    }

    
    void JitterBuffer::push(JitterEntry ent)
    {
        if (!startupSynchronized_)
        {
            pool_.release(ent.id);

            if(ent.marker)
            {
                startupSynchronized_ = true;
                nextMissingSequence_ = static_cast<std::uint16_t>(ent.sequenceNumber + 1);
                frameStartSequence_ = nextMissingSequence_.value();
            }
            return;
        }

        const auto distance = static_cast<std::uint16_t>(
            ent.sequenceNumber - frameStartSequence_);
        if (distance >= entries_.size())
        {
            pool_.release(ent.id);
            return;
        }

        const std::size_t index = ent.sequenceNumber % entries_.size();
        if (entries_[index].has_value())
        {
            pool_.release(ent.id);
            return;
        }
        entries_[index] = ent;

        if (ent.sequenceNumber == nextMissingSequence_)
        {
            advanceContiguousSequence();
        }

        if (ent.marker)
            frameEndSequence_ = ent.sequenceNumber;

        if (frameEndSequence_ && nextMissingSequence_ && isFrameComplete() &&
            static_cast<std::uint16_t>(*frameEndSequence_ + 1) == *nextMissingSequence_)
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

        nextMissingSequence_.reset();
        frameEndSequence_.reset();

        frameStartSequence_ = 0;
        startupSynchronized_ = false;
    }
}

