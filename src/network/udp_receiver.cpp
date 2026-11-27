#include "realtimewebrtc/network/udp_receiver.hpp"
#include "realtimewebrtc/memory/packet_pool.hpp"
#include "realtimewebrtc/network/slot_guard.hpp"

#include <cstddef>
#include <exception>
#include <asio/use_awaitable.hpp>
#include <asio/redirect_error.hpp>
#include <utility>
#include <stdexcept>

namespace realtimewebrtcstreamer
{

    UdpReceiver::UdpReceiver(asio::io_context& io, const std::uint16_t port,
         PacketPool& pool) :
        io_(io),
        port_(port),
        socket_(io_, 
            asio::ip::udp::endpoint(asio::ip::udp::v4(),
            port_)),
        pool_(pool) {}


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
            auto optId = pool_.acquire();
            if (!optId.has_value())
            {
                if (onPoolExhausted_)
                    onPoolExhausted_();

                optId = pool_.acquire();

                if (!optId)
                    throw std::runtime_error(
                        "PacketPool exhausted: unable to reclaim a slot");
            }

            const PacketPool::SlotId id = optId.value();

            SlotGuard guard(pool_, id);

            auto buffer = pool_.getBuffer(id);

            std::size_t bytes = co_await socket_.async_receive_from(
            asio::buffer(buffer), 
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

            pool_.commit(id, bytes);

            if (onPacket_)
                onPacket_(id);
            else
                continue;
                
            guard.dismiss();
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

    void UdpReceiver::setPoolExhaustedCallback(PoolExhaustedCallback pec)
    {
        onPoolExhausted_ = std::move(pec);
    }
}