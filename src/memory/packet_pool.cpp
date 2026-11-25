#include "realtimewebrtc/memory/packet_pool.hpp"
#include "realtimewebrtc/memory/slot_state.hpp"

#include <cstddef>
#include <numeric>
#include <limits>
#include <optional>
#include <stdexcept>

namespace realtimewebrtcstreamer
{
    std::size_t PacketPool::calculateBufferSize(
        std::size_t slotCapacity, std::size_t maxDatagramSize)
    {
        if (slotCapacity == 0 || maxDatagramSize == 0)
        {
            throw std::invalid_argument("slotCapacity and maxDatagramSize must be greater than 0");
        }

        if (slotCapacity > std::numeric_limits<std::size_t>::max() / maxDatagramSize)
        {
            throw std::overflow_error("Buffer size calculation overflows std::size_t");
        }

        return slotCapacity * maxDatagramSize;
    }

    PacketPool::PacketPool(std::size_t slotCapacity,
        std::size_t maxDatagramSize) :
        baseBuffer_(calculateBufferSize(slotCapacity,
            maxDatagramSize)),
        slotBuffer_(slotCapacity),
        freeSlots_(slotCapacity),
        head_(0),
        tail_(0),
        count_(slotCapacity)
    {
        std::iota(freeSlots_.begin(), freeSlots_.end(), std::size_t{0});

        for (std::size_t i = 0; i < slotCapacity; i++)
        {
            slotBuffer_[i].data = std::span<std::byte>(
                baseBuffer_.data() + (i * maxDatagramSize), 
                maxDatagramSize);
        }
    }

    std::optional<PacketPool::SlotId> PacketPool::acquire()
    {
        if (count_ == 0)
            return std::nullopt;

        PacketPool::SlotId slotId = freeSlots_[head_];

        if (slotBuffer_[slotId].state != SlotState::FREE)
        {
            throw std::logic_error("PacketPool invariant violated: non-FREE slot found in free-list.");
        }

        head_ = (head_ + 1) % freeSlots_.size();
        count_--;
        slotBuffer_[slotId].state = SlotState::RECEIVING;

        return slotId;
    }

    void PacketPool::release(PacketPool::SlotId sl)
    {
        if (sl >= freeSlots_.size())
            throw std::invalid_argument("Slot id is incorrect.");

        if (slotBuffer_[sl].state == SlotState::FREE)
            throw std::logic_error("Double release: slot is already FREE");

        if (count_ >= freeSlots_.size())
        {
            throw std::logic_error("PacketPool invariant violated: free-list overflow.");
        }

        slotBuffer_[sl].state = SlotState::FREE;
        slotBuffer_[sl].dataSize = 0;

        freeSlots_[tail_] = sl;
        tail_ = (tail_ + 1) % freeSlots_.size();
        count_++;
    }
}