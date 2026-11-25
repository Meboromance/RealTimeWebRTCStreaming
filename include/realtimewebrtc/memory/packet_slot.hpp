#pragma once

#include "realtimewebrtc/memory/slot_state.hpp"

#include <cassert>
#include <span>
#include <cstddef>

namespace realtimewebrtcstreamer
{
    struct PacketSlot
    {
        std::span<std::byte> data {};
        std::size_t dataSize = 0;
        SlotState state = SlotState::FREE;

        PacketSlot() = default;

        PacketSlot(std::span<std::byte> d, std::size_t size, SlotState st):
            data(d), dataSize(size), state(st)
        {
               assert(d.size() >= size);
        }
    };
}