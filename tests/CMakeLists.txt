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

include(GoogleTest)
gtest_discover_tests(RtpParserTest)
gtest_discover_tests(Memory)