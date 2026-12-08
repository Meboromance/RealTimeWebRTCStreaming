#include "realtimewebrtc/webrtc/webrtc_session.hpp"

#include <exception>
#include <rtc/peerconnection.hpp>
#include <memory>
#include <stdexcept>
#include <utility>

namespace realtimewebrtcstreamer
{
    WebRTCSession::WebRTCSession(std::shared_ptr<rtc::PeerConnection> connection) 
        : peerConnection_(std::move(connection))
    {
        if (!peerConnection_)
            throw std::invalid_argument("RTC peer connection is empty");   
    
    }

    WebRTCSession::~WebRTCSession() noexcept
    {
        try {
            close();
        } catch (std::exception ex) {
            // TODO: Log connection shutdown failure.   
        }
    }

    void WebRTCSession::close()
    {
        peerConnection_->close();
    }
}
