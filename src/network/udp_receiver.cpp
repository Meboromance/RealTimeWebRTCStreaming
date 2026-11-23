#include "realtimewebrtc/network/udp_receiver.hpp"

#include <cstddef>
#include <exception>
#include <iostream>
#include <limits>
#include <asio/use_awaitable.hpp>
#include <asio/redirect_error.hpp>
#include <stdexcept>
#include <utility>

namespace realtimewebrtcstreamer
{

    UdpReceiver::UdpReceiver(asio::io_context& io, const std::uint16_t port, size_t bufferSize) :
        io_(io),
        port_(port),
        socket_(io_, 
            asio::ip::udp::endpoint(asio::ip::udp::v4(),
            port_)),
        maxBufferSize_(validateBufferSize(bufferSize)),
        buffer_(maxBufferSize_+1)
    {
        std::cout
            << "Buffer size: " << buffer_.size()
            << ", capacity: " << buffer_.capacity()
            << '\n';
    }


    UdpReceiver::~UdpReceiver()
    {
        stop();
        
        asio::error_code ec;
        socket_.close(ec);
    }


    void UdpReceiver::start()
    {
        if (started_)
            return;
    
        started_ = true;
        isWorking = true;
        
        asio::co_spawn(io_, receiveLoop(), [this](std::exception_ptr e)
        {
            isWorking = false;
            if (onCompletion_)
                onCompletion_(e);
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
                stop();
                throw asio::system_error(ec);
            }

            if (bytes > maxBufferSize_)
                continue;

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

    void UdpReceiver::setCompletionCallback(CompletionCallback cc)
    {
        onCompletion_ = std::move(cc);
    }

    size_t UdpReceiver::validateBufferSize(std::size_t size)
    {
        if (size == 0 || size == std::numeric_limits<std::size_t>::max())
            throw std::invalid_argument("Invalid UDP buffer size");
        
        return size;
    }
}