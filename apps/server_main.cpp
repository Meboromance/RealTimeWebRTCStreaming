#include "realtimewebrtc/network/udp_receiver.hpp"
#include "realtimewebrtc/memory/packet_pool.hpp"

#include <chrono>
#include <iostream>
#include <string_view>

int main()
{
    asio::io_context io;
    std::uint16_t port = 5001;
    realtimewebrtcstreamer::PacketPool pool(4,64);

    realtimewebrtcstreamer::UdpReceiver udp(io, port, pool);
    
    udp.setCallback([&](realtimewebrtcstreamer::PacketPool::SlotId id)
    {
        auto t = pool.getPacket(id);
        std::string_view message(
            reinterpret_cast<const char*>(t.data()),t.size_bytes());

        std::cout << "Received: " << message <<
            " | Size: " << t.size_bytes() << " bytes\n";

        pool.release(id);
    });

    udp.setCompletionCallback([](std::exception_ptr e)
    {
        if (e) {
            try {
                std::rethrow_exception(e);
            } catch (const std::exception& ex) {
                std::cerr << "Receiver finished with error: " << ex.what() << '\n';
            }
        } else {
            std::cout << "Receiver receiveLoop() completed cleanly!\n";
        }
    });

    udp.start();
    
    asio::steady_timer timer(io, std::chrono::seconds(15));

    timer.async_wait([&udp](const asio::error_code& ec) {
        if (!ec) {
            std::cout << "15 seconds elapsed. Stopping UDP receiver...\n";
            udp.stop();
        }
    });

    std::cout << "Server started on port " << port << "...\n";
    io.run();

    std::cout << "io.run() finished cleanly. Exiting.\n";
    return 0;
}