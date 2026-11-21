#include "realtimewebrtc/network/udp_receiver.hpp"

#include <cstddef>
#include <exception>
#include <iostream>
#include <asio/use_awaitable.hpp>
#include <asio/redirect_error.hpp>
#include <utility>

UdpReceiver::UdpReceiver(asio::io_context& io, const uint16_t port) :
    io_(io),
    port_(port),
    socket_(io_, 
        asio::ip::udp::endpoint(asio::ip::udp::v4(),
         port_)){}


UdpReceiver::~UdpReceiver()
{
    stop();
    
    asio::error_code ec;
    socket_.close(ec);
}


void UdpReceiver::start()
{
    if (isWorking)
        return;
 
    isWorking = true;
    
    asio::co_spawn(io_, receiveLoop(), [](std::exception_ptr e)
    {
        if(e)
        {
            try
            {
                std::rethrow_exception(e);
            }
            catch(const std::exception& ex)
            {
                std::cerr << "UDP Receiver error: " << ex.what() << '\n';
            }    
        }
    });
}

asio::awaitable<void> UdpReceiver::receiveLoop()
{
    asio::error_code ec;

    while (isWorking)
    {
        std::size_t bytes = co_await socket_.async_receive_from(
            asio::buffer(buffer_), 
            sender_,
            asio::redirect_error(asio::use_awaitable, ec));

            
        if (ec == asio::error::operation_aborted)
        {
            stop();
            co_return;
        }
        if (ec)
        {
            std::cerr<<"Udp_receiver problem: " << ec << '\n';
            stop();
            co_return;
        }
        std::span<const std::byte> packet(buffer_.data(), bytes);

        if (onPacket_)
            onPacket_(packet);
    }

    co_return;
}

void UdpReceiver::stop()
{
    if (!isWorking)
        return;

    isWorking = false;
    asio::error_code ec;
    socket_.cancel(ec);
}

void UdpReceiver::setCallback(PacketCallback pc)
{
    onPacket_ = std::move(pc);
}