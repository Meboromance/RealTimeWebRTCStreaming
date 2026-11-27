#pragma once

#include "realtimewebrtc/memory/packet_pool.hpp"
namespace realtimewebrtcstreamer
{
    class SlotGuard
    {
        public:
            SlotGuard(PacketPool& pool, PacketPool::SlotId id)
                : pool_(pool), id_(id){}

            SlotGuard(const SlotGuard&) = delete;
            SlotGuard& operator= (const SlotGuard&) = delete;
            SlotGuard(SlotGuard&&) = delete;
            SlotGuard& operator= (SlotGuard&&) = delete;

            ~SlotGuard()
            {
                if (ownsSlot_)
                    pool_.release(id_);
            }

            void dismiss() noexcept
            {
                ownsSlot_ = false;
            }

        private:
            PacketPool& pool_;
            PacketPool::SlotId id_;
            bool ownsSlot_{true};
    };
}