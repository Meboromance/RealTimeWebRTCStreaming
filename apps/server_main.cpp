#include "realtimewebrtc/network/udp_receiver.hpp"

#include <chrono>
#include <iostream>

int main()
{
    asio::io_context io;
    std::uint16_t port = 5001;

    UdpReceiver udp(io, port);
    
    udp.setCallback([](std::span<const std::byte> packet)
    {
        std::cout << "Packet received: " << packet.size() << " bytes\n";
    });
    
    udp.start();
    
    asio::steady_timer timer(io, std::chrono::seconds(5));

    timer.async_wait([&udp](const asio::error_code& ec) {
        if (!ec) {
            std::cout << "5 seconds elapsed. Stopping UDP receiver...\n";
            udp.stop();
        }
    });

    std::cout << "Server started on port " << port << "...\n";
    io.run();

    std::cout << "io.run() finished cleanly. Exiting.\n";
    return 0;
}