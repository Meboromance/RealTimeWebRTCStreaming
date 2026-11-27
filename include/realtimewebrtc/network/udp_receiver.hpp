#pragma once

#include "realtimewebrtc/memory/packet_pool.hpp"

#include <asio.hpp>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <exception>

namespace realtimewebrtcstreamer
{
    class UdpReceiver
    {
        public:
            UdpReceiver(asio::io_context& io, const std::uint16_t port,
                PacketPool& pool); 
            
            ~UdpReceiver();
            UdpReceiver(const UdpReceiver&) = delete;
            UdpReceiver& operator= (const UdpReceiver&) = delete;
            UdpReceiver(UdpReceiver&&) = delete;
            UdpReceiver& operator=(UdpReceiver&&) = delete;

            void start();
            void stop();
            // asio::awaitable<void> asyncStop();

            using PacketCallback = std::function<void(PacketPool::SlotId)>;
            void setCallback(PacketCallback pc);

            using CompletionCallback = std::function<void(std::exception_ptr)>;
            void setCompletionCallback(CompletionCallback cc);

            using PoolExhaustedCallback = std::function<void()>;
            void setPoolExhaustedCallback(PoolExhaustedCallback callback);
            
        private:
            asio::io_context& io_;
            const std::uint16_t port_ = 0;
            
            asio::ip::udp::socket socket_;
            asio::ip::udp::endpoint sender_;
            asio::awaitable<void> receiveLoop();
            
            PacketPool& pool_;
            
            bool isWorking {false};
            bool started_ {false};

            PacketCallback onPacket_;
            CompletionCallback onCompletion_;
            PoolExhaustedCallback onPoolExhausted_;

            std::array<std::byte, 65536> discardBuffer_;
    };
}