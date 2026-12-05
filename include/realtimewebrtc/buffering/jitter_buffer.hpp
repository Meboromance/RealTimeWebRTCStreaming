#pragma once

#include "realtimewebrtc/buffering/jitter_buffer_stats.hpp"
#include "realtimewebrtc/buffering/frame_handle.hpp"
#include "realtimewebrtc/buffering/jitter_buffer_config.hpp"
#include "realtimewebrtc/buffering/missing_packet.hpp"
#include "realtimewebrtc/memory/packet_pool.hpp"
#include "realtimewebrtc/buffering/jitter_entry.hpp"

#include <chrono>
#include <functional>
#include <vector>
#include <cstddef>
#include <optional>
#include <cstdint>

namespace realtimewebrtcstreamer 
{
    class JitterBuffer
    {
        static constexpr std::size_t MaxPacketsPerFrame = 20;

        public:
            JitterBuffer(std::size_t capacity, PacketPool& pool, JitterBufferConfig config);
            ~JitterBuffer() noexcept;

            JitterBuffer(const JitterBuffer&) = delete;
            JitterBuffer& operator= (const JitterBuffer&) = delete;
            JitterBuffer(JitterBuffer&&) = delete;
            JitterBuffer& operator= (JitterBuffer&&) = delete;

            void push(JitterEntry entry);
            void reset() noexcept;

            using FrameCallback = std::function<void(FrameHandle<MaxPacketsPerFrame>)>;
            void setFrameCallback(FrameCallback callback);

            [[nodiscard]]
            std::optional<std::chrono::steady_clock::time_point> nextDeadline() const noexcept;
            void expire(std::chrono::steady_clock::time_point now);

            [[nodiscard]]
            JitterBufferStats stats() const noexcept;

        private:
            void discardFrame(std::uint32_t timestamp);

            [[nodiscard]]
            bool acceptPacket(JitterEntry entry);
            void extractFrameSlots(std::uint16_t startSequence, std::uint16_t endSequence);
            void synchronize(JitterEntry entry);

            [[nodiscard]]
            bool isFrameComplete(std::uint16_t startSequence, std::uint16_t endSequence) const noexcept;
            void advanceContiguousSequence() noexcept;
            std::optional<std::uint16_t> findFrameEnd(std::uint16_t startSequence) const noexcept;

            std::vector<MissingPacket>::iterator findMissingPacket(std::uint16_t sequence);
            void detectMissing(std::uint16_t sequence, std::chrono::steady_clock::time_point now);
            void registerMissing(std::uint16_t sequence, std::chrono::steady_clock::time_point now);
            void resolveMissing(std::uint16_t sequence);

            void processFrames(std::chrono::steady_clock::time_point now);
            void deliverFrame(std::uint16_t startSequence, std::uint16_t endSequence);

            [[nodiscard]]
            bool isReorderWindowExceeded() const noexcept;

        private:
            std::vector<std::optional<JitterEntry>> entries_;
            std::vector<PacketPool::SlotId> frameSlots_;
            std::vector<MissingPacket> missingPackets_;

            PacketPool& pool_;
            JitterBufferConfig config_;

            std::optional<std::uint16_t> nextMissingSequence_;
            std::uint16_t frameStartSequence_ {};
            std::optional<std::uint16_t> highestReceivedSequence_;
            std::optional<std::uint32_t> discardingTimestamp_;

            bool startupSynchronized_ {false};
            bool awaitingNextFrame_ {false};
            FrameCallback onFrameReady_;

            JitterBufferStats stats_;
    };
}