#pragma once

#include "realtimewebrtc/memory/packet_slot.hpp"
#include "realtimewebrtc/memory/slot_state.hpp"

#include <optional>
#include <span>
#include <vector>
#include <cstddef>

namespace realtimewebrtcstreamer
{
    class PacketPool
    {
        public:
            PacketPool(std::size_t slotCapacity, std::size_t maxDatagramSize);

            PacketPool(const PacketPool&) = delete;
            PacketPool& operator= (const PacketPool&) = delete;

            PacketPool(PacketPool&&) = delete;
            PacketPool& operator= (PacketPool&&) = delete;

            using SlotId = std::size_t;
            std::optional<SlotId> acquire();
            void release(SlotId n) noexcept;

            std::span<std::byte> getBuffer(SlotId id);
            void commit(SlotId id, std::size_t receivedSize);
            std::span<const std::byte> getPacket(SlotId id) const;

            [[nodiscard]]
            size_t available() const noexcept;

        private:
            static std::size_t calculateBufferSize(std::size_t slotCapacity,
                 std::size_t maxDatagramSize);

        private:
            std::vector<std::byte>  baseBuffer_;
            std::vector<PacketSlot> slotBuffer_;

            std::vector<SlotId> freeSlots_;
            SlotId head_;
            SlotId tail_;
            std::size_t count_;

    };
}