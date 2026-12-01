#pragma once

#include "realtimewebrtc/memory/packet_pool.hpp"

#include <array>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <algorithm>
#include <cstdint>
#include <utility>

namespace realtimewebrtcstreamer
{
    template<std::size_t MaxPacketsPerFrame>
    class FrameHandle
    {
        public:
            FrameHandle(PacketPool& pool, std::span<const PacketPool::SlotId> slots,
                std::uint32_t timestamp) 
                : timestamp_(timestamp),
                  count_(0),
                  pool_(&pool)
            {
                if (slots.size() > MaxPacketsPerFrame)
                    throw std::invalid_argument("Slot size is too big");

                std::ranges::copy(slots, buffer_.begin());
                count_ = slots.size();
            }
            
            ~FrameHandle()
            {
                if (pool_ != nullptr)
                {
                    for (size_t i = 0; i < count_; i++)
                    {
                        pool_->release(buffer_[i]);
                    }
                }
            }
            
            FrameHandle(const FrameHandle& other) = delete;
            FrameHandle& operator=(const FrameHandle&) = delete;

            FrameHandle(FrameHandle&& other) noexcept
                : timestamp_(other.timestamp_)
                , count_(other.count_) , pool_(other.pool_)
            {
                std::copy_n(other.buffer_.begin(), other.count_, buffer_.begin());
                
                other.pool_ = nullptr;
                other.count_ = 0;
                other.timestamp_ = 0;
            };
            FrameHandle& operator= (FrameHandle&& other) noexcept
            {
                if (this != &other)
                {
                    if (pool_ != nullptr)
                    {
                        for (size_t i = 0; i < count_; i++)
                        {
                            pool_->release(buffer_[i]);
                        }
                    }

                    std::copy_n(other.buffer_.begin(), other.count_, buffer_.begin());
                    timestamp_ = other.timestamp_;
                    count_ = other.count_;
                    pool_ = other.pool_;

                    other.pool_ = nullptr;
                    other.count_ = 0;
                    other.timestamp_ = 0;
                }

                return *this;
            };

            [[nodiscard]] 
            std::span<const PacketPool::SlotId> slots() const noexcept
            {
                return std::span<const PacketPool::SlotId>(buffer_.data(), count_);
            };

            [[nodiscard]]
            std::uint32_t getTimestamp() const noexcept
            {
                return timestamp_;
            }

            [[nodiscard]]
            std::size_t getCountOfElements() const noexcept
            {
                return count_;
            }

        private:
            std::array<PacketPool::SlotId, MaxPacketsPerFrame> buffer_;
            std::uint32_t timestamp_;
            std::size_t count_;
            PacketPool* pool_;
    };
}