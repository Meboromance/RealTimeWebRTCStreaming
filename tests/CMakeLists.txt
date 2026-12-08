add_executable(
    RtpParserTest rtp_parser_test.cpp
)

target_link_libraries(RtpParserTest PRIVATE 
    GTest::gtest_main
    realtimewebrtcstreaming::core
)

add_executable(
    Memory packet_pool_test.cpp
)

target_link_libraries(Memory PRIVATE 
    GTest::gtest_main
    realtimewebrtcstreaming::core
)

add_executable(
    UDP udp_receiver_test.cpp
)

target_link_libraries(UDP PRIVATE
    GTest::gtest_main
    realtimewebrtcstreaming::core
)

add_executable(F_H 
    frame_handle_test.cpp
)

target_link_libraries(F_H PRIVATE
    GTest::gtest_main
    realtimewebrtcstreaming::core
)

add_executable(Jitter
    jitter_buffer_test.cpp
)

target_link_libraries(Jitter PRIVATE
    GTest::gtest_main
    realtimewebrtcstreaming::core
)

add_executable(Depacketizer
    h264_depacketizer_test.cpp
)

target_link_libraries(Depacketizer PRIVATE
    GTest::gtest_main
    realtimewebrtcstreaming::core
)

add_executable(Session
    webrtc/webrtc_session.cpp
    webrtc/session_manager_test.cpp
)

target_link_libraries(Session PRIVATE
    GTest::gtest_main
    realtimewebrtcstreaming::webrtc
    LibDataChannel::LibDataChannel
)

include(GoogleTest)
gtest_discover_tests(RtpParserTest)
gtest_discover_tests(Memory)
gtest_discover_tests(UDP)
gtest_discover_tests(F_H)
gtest_discover_tests(Jitter)
gtest_discover_tests(Depacketizer)
gtest_discover_tests(Session)