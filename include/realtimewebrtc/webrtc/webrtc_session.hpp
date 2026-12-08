#pragma once

#include <memory>

namespace rtc
{
    class PeerConnection;
}

namespace realtimewebrtcstreamer
{
    class WebRTCSession
    {
        public:
            explicit WebRTCSession(std::shared_ptr<rtc::PeerConnection> peerConnection);
            ~WebRTCSession() noexcept;

            WebRTCSession(const WebRTCSession&) = delete; 
            WebRTCSession& operator= (const WebRTCSession&) = delete;

            WebRTCSession(WebRTCSession&&) = delete;
            WebRTCSession& operator= (WebRTCSession&&) = delete;

            void close();

        private:
            std::shared_ptr<rtc::PeerConnection> peerConnection_;
    };
}