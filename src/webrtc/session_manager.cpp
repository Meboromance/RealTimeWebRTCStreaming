#include "realtimewebrtc/webrtc/session_manager.hpp"
#include "realtimewebrtc/webrtc/webrtc_session.hpp"

#include <cstddef>
#include <exception>
#include <memory>
#include <mutex>
#include <rtc/peerconnection.hpp>
#include <unordered_map>
#include <utility>
#include <stdexcept>

namespace realtimewebrtcstreamer 
{
    SessionManager::SessionInfo SessionManager::createSession()
    {
        auto connection = std::make_shared<rtc::PeerConnection>();
        auto webSession = std::make_shared<WebRTCSession>(std::move(connection));
        
        std::lock_guard lock(mutex_);

        auto id = nextSessionId_++;
        auto [it, inserted] = sessions_.try_emplace(id, webSession);

        if (!inserted)
            throw std::logic_error("Duplicate session ID");
    
        return SessionInfo{id, std::move(webSession)};
    }

    std::shared_ptr<WebRTCSession> SessionManager::findSession(SessionManager::SessionId id) const
    {
        std::lock_guard lock(mutex_);

        auto it = sessions_.find(id);

        if (it != sessions_.end())
            return it->second;
        
        return nullptr;
    }

    bool SessionManager::removeSession(SessionManager::SessionId id)
    {
        std::shared_ptr<WebRTCSession> webSession;
        {
            std::lock_guard lock(mutex_);

            auto it = sessions_.find(id);

            if (it == sessions_.end())
                return false;
            
            webSession = std::move(it->second);
            sessions_.erase(it);
        }
        webSession->close();

        return true;
    }

    std::size_t SessionManager::sessionCount() const
    {
        std::lock_guard lock(mutex_);
        return sessions_.size();
    }

    void SessionManager::closeAll()
    {
        decltype(sessions_) webSession;
    
        {
            std::lock_guard lock(mutex_);
            webSession.swap(sessions_);
        }

        std::exception_ptr firstException;

        for (auto& [id, session] : webSession)
        {
            try 
            {
                session->close();
            }
            catch (...)
            {
                if (!firstException)
                    firstException = std::current_exception();
            }
        }
        if (firstException)
        {
            std::rethrow_exception(firstException);
        }
    }

    SessionManager::~SessionManager() noexcept
    {
        try
        {
            closeAll();
        }
        catch (...) 
        {
            // TODO: Log connection shutdown failure.   
        }
    }
}