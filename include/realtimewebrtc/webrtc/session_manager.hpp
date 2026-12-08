#pragma once

#include "realtimewebrtc/webrtc/webrtc_session.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <unordered_map>
#include <mutex>

namespace realtimewebrtcstreamer 
{
    class SessionManager
    {
        public:
            using SessionId = std::uint64_t;

            struct SessionInfo 
            {
                SessionId id;
                std::shared_ptr<WebRTCSession> session;
            };

            SessionManager() = default;
            ~SessionManager() noexcept;

            SessionManager(const SessionManager&) = delete;
            SessionManager& operator= (const SessionManager&) = delete;
            SessionManager(SessionManager&&) = delete;
            SessionManager& operator= (SessionManager&&) = delete;

            [[nodiscard]]
            SessionInfo createSession();

            [[nodiscard]]
            std::shared_ptr<WebRTCSession> findSession(SessionId id) const;

            bool removeSession(SessionId id);
            void closeAll();

            [[nodiscard]]
            std::size_t sessionCount() const;

        private:
            std::unordered_map<SessionId, std::shared_ptr<WebRTCSession>> sessions_;

            SessionId nextSessionId_ {0};    

            mutable std::mutex mutex_;
        
    };
}