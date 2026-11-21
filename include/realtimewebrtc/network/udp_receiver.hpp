#pragma once

#include <asio.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <functional>


class UdpReceiver
{
    public:
        UdpReceiver(asio::io_context& io, const std::uint16_t port); 
        
        ~UdpReceiver();
        UdpReceiver(const UdpReceiver&) = delete;
        UdpReceiver& operator= (const UdpReceiver&) = delete;

        void start();
        void stop();

        using PacketCallback = std::function<void(std::span<const std::byte> packetData)>;
        void setCallback(PacketCallback pc);

    private:
        asio::io_context& io_;
        const std::uint16_t port_ = 0;

        asio::ip::udp::socket socket_;
        asio::ip::udp::endpoint sender_;
        asio::awaitable<void> receiveLoop();

        std::array<std::byte, 2000> buffer_;
        bool isWorking {false};

        PacketCallback onPacket_;
};