#include "realtimewebrtc/webrtc/webrtc_session.hpp"

#include <gtest/gtest.h>
#include <rtc/peerconnection.hpp>

#include <memory>
#include <stdexcept>
#include <chrono>
#include <thread>

namespace realtimewebrtcstreamer
{
    namespace
    {
        bool waitForClosed(const rtc::PeerConnection& connection,
            std::chrono::milliseconds timeout = std::chrono::seconds(2))
        {
            const auto deadline = std::chrono::steady_clock::now() + timeout;

            while (connection.state() != rtc::PeerConnection::State::Closed)
            {
                if (std::chrono::steady_clock::now() >= deadline)
                    return false;

                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }

            return true;
        }
    }

    TEST(WebRTCSessionTest, NullPeerConnection)
    {
        EXPECT_THROW(WebRTCSession{nullptr}, std::invalid_argument);
    }

    TEST(WebRTCSessionTest, ValidPeerConnection)
    {
        auto connection = std::make_shared<rtc::PeerConnection>();

        EXPECT_NO_THROW(
        {
            WebRTCSession session(connection);

            EXPECT_EQ(
                connection->state(), rtc::PeerConnection::State::New);
        });
    }

    TEST(WebRTCSessionTest, CloseSession)
    {
        auto connection = std::make_shared<rtc::PeerConnection>();
        WebRTCSession session(connection);

        ASSERT_NO_THROW(session.close());
        EXPECT_TRUE(waitForClosed(*connection));
    }

    TEST(WebRTCSessionTest, RepeatedClose)
    {
        auto connection = std::make_shared<rtc::PeerConnection>();
        WebRTCSession session(connection);

        ASSERT_NO_THROW(session.close());
        ASSERT_NO_THROW(session.close());
        ASSERT_NO_THROW(session.close());

        ASSERT_TRUE(waitForClosed(*connection));
        EXPECT_NO_THROW(session.close());
    }

    TEST(WebRTCSessionTest, DestructorClosesConnection)
    {
        auto connection = std::make_shared<rtc::PeerConnection>();

        {
            WebRTCSession session(connection);
            ASSERT_EQ(connection->state(),rtc::PeerConnection::State::New);
        }
        
        EXPECT_TRUE(waitForClosed(*connection));
    }
}