#include "realtimewebrtc/webrtc/session_manager.hpp"
#include "realtimewebrtc/webrtc/webrtc_session.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <unordered_set>

namespace realtimewebrtcstreamer
{
    TEST(SessionManagerTest, InitiallyEmpty)
    {
        SessionManager manager;

        EXPECT_EQ(manager.sessionCount(), 0u);
    }

    TEST(SessionManagerTest, CreateSession)
    {
        SessionManager manager;

        auto [id, session] = manager.createSession();

        ASSERT_NE(session, nullptr);
        EXPECT_EQ(manager.sessionCount(), 1u);
        EXPECT_EQ(manager.findSession(id), session);
    }

    TEST(SessionManagerTest, UniqueSessionIds)
    {
        SessionManager manager;

        constexpr std::size_t sessionCount = 10;

        std::unordered_set<SessionManager::SessionId> ids;

        for (std::size_t i = 0; i < sessionCount; ++i)
        {
            auto [id, session] = manager.createSession();

            ASSERT_NE(session, nullptr);
            EXPECT_TRUE(ids.insert(id).second);
        }

        EXPECT_EQ(ids.size(), sessionCount);
        EXPECT_EQ(manager.sessionCount(), sessionCount);
    }

    TEST(SessionManagerTest, FindExistingSession)
    {
        SessionManager manager;

        auto first = manager.createSession();
        auto second = manager.createSession();

        ASSERT_NE(first.session, nullptr);
        ASSERT_NE(second.session, nullptr);

        EXPECT_EQ(manager.findSession(first.id), first.session);
        EXPECT_EQ(manager.findSession(second.id), second.session);

        EXPECT_NE(first.session, second.session);
    }

    TEST(SessionManagerTest, FindUnknownSession)
    {
        SessionManager manager;

        EXPECT_EQ(manager.findSession(0), nullptr);
        EXPECT_EQ(manager.sessionCount(), 0u);
    }

    TEST(SessionManagerTest, RemoveSession)
    {
        SessionManager manager;

        auto first = manager.createSession();
        auto second = manager.createSession();

        ASSERT_EQ(manager.sessionCount(), 2u);

        ASSERT_TRUE(manager.removeSession(first.id));

        EXPECT_EQ(manager.sessionCount(), 1u);
        EXPECT_EQ(manager.findSession(first.id), nullptr);
        EXPECT_EQ(manager.findSession(second.id), second.session);
    }

    TEST(SessionManagerTest, RemoveUnknownSession)
    {
        SessionManager manager;

        EXPECT_FALSE(manager.removeSession(0));
        EXPECT_EQ(manager.sessionCount(), 0u);
    }

    TEST(SessionManagerTest, RepeatedRemove)
    {
        SessionManager manager;

        auto [id, session] = manager.createSession();

        ASSERT_TRUE(manager.removeSession(id));

        EXPECT_FALSE(manager.removeSession(id));
        EXPECT_EQ(manager.sessionCount(), 0u);
    }

    TEST(SessionManagerTest, CloseAllSessions)
    {
        SessionManager manager;

        auto first = manager.createSession();
        auto second = manager.createSession();
        auto third = manager.createSession();

        ASSERT_EQ(manager.sessionCount(), 3u);

        ASSERT_NO_THROW(manager.closeAll());

        EXPECT_EQ(manager.sessionCount(), 0u);

        EXPECT_EQ(manager.findSession(first.id), nullptr);
        EXPECT_EQ(manager.findSession(second.id), nullptr);
        EXPECT_EQ(manager.findSession(third.id), nullptr);
    }

    TEST(SessionManagerTest, CreateAfterCloseAll)
    {
        SessionManager manager;

        auto first = manager.createSession();

        ASSERT_NO_THROW(manager.closeAll());
        ASSERT_EQ(manager.sessionCount(), 0u);

        auto second = manager.createSession();

        ASSERT_NE(second.session, nullptr);

        EXPECT_NE(first.id, second.id);
        EXPECT_EQ(manager.sessionCount(), 1u);

        EXPECT_EQ(manager.findSession(first.id), nullptr);
        EXPECT_EQ(manager.findSession(second.id), second.session);
    }

    TEST(SessionManagerTest, ExternalOwnershipAfterRemove)
    {
        SessionManager manager;

        auto [id, session] = manager.createSession();

        ASSERT_NE(session, nullptr);

        std::weak_ptr<WebRTCSession> observer = session;

        ASSERT_TRUE(manager.removeSession(id));

        EXPECT_EQ(manager.sessionCount(), 0u);
        EXPECT_EQ(manager.findSession(id), nullptr);

        EXPECT_FALSE(observer.expired());
        EXPECT_EQ(observer.lock(), session);

        session.reset();

        EXPECT_TRUE(observer.expired());
    }

    TEST(SessionManagerTest, ManagerRetainsOwnership)
    {
        SessionManager manager;

        auto [id, session] = manager.createSession();

        std::weak_ptr<WebRTCSession> observer = session;

        session.reset();

        ASSERT_FALSE(observer.expired());
        EXPECT_NE(manager.findSession(id), nullptr);

        ASSERT_TRUE(manager.removeSession(id));

        EXPECT_TRUE(observer.expired());
    }

    TEST(SessionManagerTest, DestructorReleasesOwnership)
    {
        std::weak_ptr<WebRTCSession> observer;

        {
            SessionManager manager;

            auto [id, session] = manager.createSession();

            observer = session;

            ASSERT_FALSE(observer.expired());

            session.reset();

            EXPECT_FALSE(observer.expired());
        }

        EXPECT_TRUE(observer.expired());
    }

    TEST(SessionManagerTest, RepeatedCloseAll)
    {
        SessionManager manager;

        auto first = manager.createSession();
        auto second = manager.createSession();

        ASSERT_NO_THROW(manager.closeAll());

        EXPECT_NO_THROW(manager.closeAll());
        EXPECT_NO_THROW(manager.closeAll());

        EXPECT_EQ(manager.sessionCount(), 0u);
    }
}