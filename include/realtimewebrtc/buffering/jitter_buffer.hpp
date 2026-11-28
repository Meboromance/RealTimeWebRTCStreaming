#pragma once

#include "realtimewebrtc/memory/packet_pool.hpp"
#include "realtimewebrtc/buffering/jitter_slot.hpp"

#include <vector>
#include <cstddef>
#include <optional>

namespace realtimewebrtcstreamer 
{
    class JitterBuffer
    {
        public:
            JitterBuffer(std::size_t capacity, PacketPool& pool);
            JitterBuffer(const JitterBuffer&) = delete;
            JitterBuffer& operator= (const JitterBuffer&) = delete;
            JitterBuffer(JitterBuffer&&) = delete;
            JitterBuffer& operator= (JitterBuffer&&) = delete;

            void push(std::uint16_t sequence, PacketPool::SlotId id);

            std::optional<PacketPool::SlotId> pop();

            void reset();

        private:
            std::vector<JitterEntry> entries_;
            PacketPool& pool_;

            std::optional<std::uint16_t> expectedSequence_;
            std::uint16_t frameStartSequence_ {0};
            std::uint16_t frameEndSequence_ {0};
    };
}