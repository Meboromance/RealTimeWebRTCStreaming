add_executable(
    RtpParserTest rtp_parser_test.cpp
)

target_link_libraries(RtpParserTest PRIVATE 
    GTest::gtest_main
    realtimewebrtcstreaming::core
)

include(GoogleTest)
gtest_discover_tests(RtpParserTest)