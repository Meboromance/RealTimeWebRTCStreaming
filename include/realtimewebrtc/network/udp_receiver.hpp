#pragma once

#include <asio.hpp>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <span>
#include <functional>
#include <exception>

namespace realtimewebrtcstreamer
{
    class UdpReceiver
    {
        public:
            UdpReceiver(asio::io_context& io, const std::uint16_t port, std::size_t bufferSize); 
            
            ~UdpReceiver();
            UdpReceiver(const UdpReceiver&) = delete;
            UdpReceiver& operator= (const UdpReceiver&) = delete;

            void start();
            void stop();

            using PacketCallback = std::function<void(std::span<const std::byte> packetData)>;
            void setCallback(PacketCallback pc);

            using CompletionCallback = std::function<void(std::exception_ptr)>;
            void setCompletionCallback(CompletionCallback cc);

        private:
            std::size_t validateBufferSize(std::size_t size);

        private:
            asio::io_context& io_;
            const std::uint16_t port_ = 0;
            
            asio::ip::udp::socket socket_;
            asio::ip::udp::endpoint sender_;
            asio::awaitable<void> receiveLoop();
            
            std::size_t maxBufferSize_ = 0;;
            std::vector<std::byte> buffer_;
            
            bool isWorking {false};
            bool started_ {false};

            PacketCallback onPacket_;
            CompletionCallback onCompletion_;
    };
}