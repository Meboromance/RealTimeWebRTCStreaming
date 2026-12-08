#include "realtimewebrtc/webrtc/session_manager.hpp"
#include "realtimewebrtc/webrtc/webrtc_session.hpp"

#include <gtest/gtest.h>
#include <cstddef>
#include <memory>
#include <thread>
#include <unordered_set>
#include <barrier>
#include <vector>
#include <array>
#include <exception>
#include <algorithm>
#include <atomic>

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

    TEST(SessionManagerTest, ConcurrentCreateSessions)
    {
        constexpr std::size_t threadCount = 4;
        constexpr std::size_t sessionsPerThread = 10;
        constexpr std::size_t totalSessions = threadCount * sessionsPerThread;

        SessionManager manager;

        using SessionId = SessionManager::SessionId;
        std::array<std::array<SessionId, sessionsPerThread>, threadCount> ids{};

        std::array<std::exception_ptr, threadCount> errors{};
        std::barrier syncPoint(threadCount);

        auto worker = [&](std::size_t threadIndex)
        {
            syncPoint.arrive_and_wait();
            try
            {
                for (std::size_t i = 0; i < sessionsPerThread; ++i)
                {
                    auto [sessionId, session] = manager.createSession();
                    ids[threadIndex][i] = sessionId;
                }
            }
            catch (...)
            {
                errors[threadIndex] = std::current_exception();
            }
        };

        std::vector<std::jthread> threads;
        threads.reserve(threadCount);

        for (std::size_t i = 0; i < threadCount; ++i)
        {
            threads.emplace_back(worker, i);
        }

        for (auto& thread : threads)
        {
            thread.join();
        }

        for (const auto& error : errors)
        {
            if (error)
                std::rethrow_exception(error);
        }

        ASSERT_EQ(manager.sessionCount(), totalSessions);

        std::unordered_set<SessionId> uniqueIds;
        uniqueIds.reserve(totalSessions);

        for (const auto& threadIds : ids)
        {
            for (const auto sessionId : threadIds)
            {
                EXPECT_TRUE(uniqueIds.insert(sessionId).second);
                EXPECT_NE(manager.findSession(sessionId), nullptr);
            }
        }

        EXPECT_EQ(uniqueIds.size(), totalSessions);
    }

    TEST(SessionManagerTest, ConcurrentFindAndRemove)
    {
        constexpr std::size_t threadCount = 2;

        SessionManager manager;
        using SessionId = SessionManager::SessionId;

        std::barrier syncPoint(threadCount);
        std::array<std::exception_ptr, threadCount> errors{};

        auto [id, session] = manager.createSession();
        std::weak_ptr<WebRTCSession> observer = session;
        session.reset();

        auto finder = [&](SessionId id)
        {
            auto ptr = manager.findSession(id);
            syncPoint.arrive_and_wait();

            syncPoint.arrive_and_wait();

            EXPECT_NE(ptr, nullptr);
            auto nextPtr = manager.findSession(id);
            EXPECT_EQ(nextPtr, nullptr);
            EXPECT_FALSE(observer.expired());
            EXPECT_EQ(observer.lock(), ptr);

            ptr.reset();
            EXPECT_TRUE(observer.expired());
        };

        bool removed = false;
        auto remover = [&](SessionId id)
        {
            syncPoint.arrive_and_wait();
            try
            {
                removed = manager.removeSession(id);
            }
            catch (...)
            {
                errors[1] = std::current_exception();
            }
            syncPoint.arrive_and_wait();
        };

        std::jthread t1(finder, id);
        std::jthread t2(remover, id);

        t1.join();
        t2.join();

        for (const auto& error : errors)
        {
            if (error)
                std::rethrow_exception(error);
        }

        EXPECT_TRUE(removed);
        EXPECT_EQ(manager.sessionCount(), 0u);
        EXPECT_TRUE(observer.expired());
    }

    TEST(SessionManagerTest, ConcurrentRemoveSameSession)
    {
        constexpr std::size_t threadCount = 2;

        SessionManager manager;
        using SessionId = SessionManager::SessionId;

        auto [id, session] = manager.createSession();

        std::weak_ptr<WebRTCSession> observer = session;
        session.reset();

        std::array<bool, threadCount> results{};
        std::array<std::exception_ptr, threadCount> errors{};


        std::barrier sync_point(threadCount);
        auto worker = [&](std::size_t threadId)
        {
            sync_point.arrive_and_wait();
            try {
                results[threadId] = manager.removeSession(id);
            } 
            catch (...)
            {
                errors[threadId] = std::current_exception();
            }
        };

        std::jthread t1(worker, 0);
        std::jthread t2(worker, 1);

        t1.join();
        t2.join();

        for (const auto& error : errors)
        {
            if (error)
                std::rethrow_exception(error);
        }
        const auto successfulRemovals = std::ranges::count(results, true);

        EXPECT_EQ(successfulRemovals, 1);
        EXPECT_EQ(manager.sessionCount(), 0u);
        EXPECT_EQ(manager.findSession(id), nullptr);
        EXPECT_TRUE(observer.expired());
    }

    TEST(SessionManagerTest, ConcurrentCreateAndCloseAll)
    {
        constexpr std::size_t sessionsPerThread = 20;
        constexpr std::size_t initialSessionCount = 10;

        SessionManager manager;

        using SessionId = SessionManager::SessionId;

        std::array<SessionId, initialSessionCount> initialIds{};
        std::array<SessionId, sessionsPerThread> createdIds{};

        std::array<std::weak_ptr<WebRTCSession>, sessionsPerThread> observers{};

        for (auto& id : initialIds)
        {
            auto info = manager.createSession();
            id = info.id;
        }

        ASSERT_EQ(manager.sessionCount(), initialSessionCount);

        std::barrier syncPoint(2);
        std::array<std::exception_ptr, 2> errors{};

        auto creator = [&]()
        {
            syncPoint.arrive_and_wait();
            try
            {
                for (std::size_t i = 0; i < sessionsPerThread; ++i)
                {
                    auto [id, session] = manager.createSession();

                    createdIds[i] = id;
                    observers[i] = session;
                }
            }
            catch (...)
            {
                errors[0] = std::current_exception();
            }
        };

        auto closer = [&]()
        {
            syncPoint.arrive_and_wait();

            try
            {
                manager.closeAll();
            }
            catch (...)
            {
                errors[1] = std::current_exception();
            }
        };

        std::jthread creatorThread(creator);
        std::jthread closerThread(closer);

        creatorThread.join();
        closerThread.join();

        for (const auto& error : errors)
        {
            if (error)
                std::rethrow_exception(error);
        }

        for (const auto id : initialIds)
        {
            EXPECT_EQ(manager.findSession(id), nullptr);
        }

        std::unordered_set<SessionId> uniqueIds(initialIds.begin(),initialIds.end());

        std::size_t remainingSessions = 0;

        for (std::size_t i = 0; i < sessionsPerThread; ++i)
        {
            EXPECT_TRUE(uniqueIds.insert(createdIds[i]).second);

            auto session = manager.findSession(createdIds[i]);

            if (session)
            {
                ++remainingSessions;

                EXPECT_FALSE(observers[i].expired());
                EXPECT_EQ(observers[i].lock(), session);
            }
            else
            {
                EXPECT_TRUE(observers[i].expired());
            }
        }

        EXPECT_EQ(manager.sessionCount(), remainingSessions);
        EXPECT_LE(remainingSessions, sessionsPerThread);

        ASSERT_NO_THROW(manager.closeAll());

        EXPECT_EQ(manager.sessionCount(), 0u);

        for (const auto& observer : observers)
        {
            EXPECT_TRUE(observer.expired());
        }
    }

    TEST(SessionManagerTest, ConcurrentSessionCount)
    {
        constexpr std::size_t initialSessionCount = 20;
        constexpr std::size_t newSessionCount = 20;

        constexpr std::size_t maxPossibleSessions =
            initialSessionCount + newSessionCount;

        SessionManager manager;

        using SessionId = SessionManager::SessionId;

        std::array<SessionId, initialSessionCount> initialIds{};
        std::array<SessionId, newSessionCount> newIds{};

        for (auto& id : initialIds)
        {
            auto info = manager.createSession();
            id = info.id;
        }

        ASSERT_EQ(manager.sessionCount(), initialSessionCount);

        std::barrier syncPoint(3);

        std::atomic<bool> creatorDone{false};
        std::atomic<bool> removerDone{false};

        std::array<std::exception_ptr, 3> errors{};

        std::size_t successfulRemovals = 0;
        std::size_t readCount = 0;

        bool validCounts = true;

        auto creator = [&]()
        {
            syncPoint.arrive_and_wait();

            try
            {
                for (auto& id : newIds)
                {
                    auto info = manager.createSession();
                    id = info.id;
                }
            }
            catch (...)
            {
                errors[0] = std::current_exception();
            }

            creatorDone.store(true, std::memory_order_release);
        };

        auto remover = [&]()
        {
            syncPoint.arrive_and_wait();

            try
            {
                for (const auto id : initialIds)
                {
                    if (manager.removeSession(id))
                        ++successfulRemovals;
                }
            }
            catch (...)
            {
                errors[1] = std::current_exception();
            }

            removerDone.store(true, std::memory_order_release);
        };

        auto reader = [&]()
        {
            syncPoint.arrive_and_wait();

            try
            {
                do
                {
                    const auto count = manager.sessionCount();

                    if (count > maxPossibleSessions)
                        validCounts = false;

                    ++readCount;

                    std::this_thread::yield();
                }
                while (
                    !creatorDone.load(std::memory_order_acquire) ||
                    !removerDone.load(std::memory_order_acquire)
                );
            }
            catch (...)
            {
                errors[2] = std::current_exception();
            }
        };

        std::jthread creatorThread(creator);
        std::jthread removerThread(remover);
        std::jthread readerThread(reader);

        creatorThread.join();
        removerThread.join();
        readerThread.join();

        for (const auto& error : errors)
        {
            if (error)
                std::rethrow_exception(error);
        }

        EXPECT_TRUE(validCounts);
        EXPECT_GT(readCount, 0u);

        EXPECT_EQ(successfulRemovals, initialSessionCount);
        EXPECT_EQ(manager.sessionCount(), newSessionCount);

        for (const auto id : initialIds)
        {
            EXPECT_EQ(manager.findSession(id), nullptr);
        }

        for (const auto id : newIds)
        {
            EXPECT_NE(manager.findSession(id), nullptr);
        }
    }
}