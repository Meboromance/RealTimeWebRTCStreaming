#pragma once

#include "realtimewebrtc/buffering/jitter_buffer_config.hpp"
#include "realtimewebrtc/buffering/missing_packet.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace realtimewebrtcstreamer 
{
    class MissingPacketTracker
    {
        public:
            using Clock = std::chrono::steady_clock;
            using TimePoint = Clock::time_point;

            MissingPacketTracker(std::size_t capacity, JitterBufferConfig config);

            MissingPacketTracker(const MissingPacketTracker&) = delete;
            MissingPacketTracker& operator=(const MissingPacketTracker&) = delete;
            MissingPacketTracker(MissingPacketTracker&&) = delete;
            MissingPacketTracker& operator=(MissingPacketTracker&&) = delete;

            void detectMissing(std::uint16_t receivedSequence, TimePoint now);
            void resolveMissing(std::uint16_t sequence) noexcept;
            void pruneBefore(std::uint16_t oldStart, std::uint16_t newStart) noexcept;

            void setHighestReceivedSequence(std::uint16_t sequence) noexcept;
            void clearMissing() noexcept;
            void reset() noexcept;

            [[nodiscard]]
            std::optional<TimePoint> nextDeadline() const noexcept;

            [[nodiscard]]
            bool isReorderWindowExceeded() const noexcept;

        private:
            void registerMissing(std::uint16_t sequence, TimePoint now);

            [[nodiscard]]
            std::vector<MissingPacket>::iterator findMissingPacket(std::uint16_t sequence) noexcept;

        private:
            std::vector<MissingPacket> missingPackets_;
            std::optional<std::uint16_t> highestReceivedSequence_;

            std::size_t capacity_;
            JitterBufferConfig config_;
    };
}