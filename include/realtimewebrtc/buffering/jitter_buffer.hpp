#pragma once

#include "realtimewebrtc/buffering/frame_handle.hpp"
#include "realtimewebrtc/memory/packet_pool.hpp"
#include "realtimewebrtc/buffering/jitter_entry.hpp"

#include <functional>
#include <vector>
#include <cstddef>
#include <optional>
#include <cstdint> 
#include <optional>

namespace realtimewebrtcstreamer 
{
    class JitterBuffer
    {
        static constexpr std::size_t MaxPacketsPerFrame = 20;

        public:
            JitterBuffer(std::size_t capacity, PacketPool& pool);
            ~JitterBuffer() noexcept;

            JitterBuffer(const JitterBuffer&) = delete;
            JitterBuffer& operator= (const JitterBuffer&) = delete;
            JitterBuffer(JitterBuffer&&) = delete;
            JitterBuffer& operator= (JitterBuffer&&) = delete;

            void push(JitterEntry entry);
            void reset() noexcept;

            using FrameCallback = std::function<void(FrameHandle<MaxPacketsPerFrame>)>;
            void setFrameCallback(FrameCallback callback);

        private:
            void discardFrame(std::uint16_t currentSequence);
            void extractFrameSlots();

            [[nodiscard]]
            bool isFrameComplete() const noexcept;
            void advanceContiguousSequence() noexcept;

        private:
            std::vector<std::optional<JitterEntry>> entries_;
            std::vector<PacketPool::SlotId> frameSlots_;
            PacketPool& pool_;

            std::optional<std::uint16_t> nextMissingSequence_;
            std::uint16_t frameStartSequence_ {};
            std::optional<std::uint16_t> frameEndSequence_;

            bool startupSynchronized_ {false};
            FrameCallback onFrameReady_;
    };
}