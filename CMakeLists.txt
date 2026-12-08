cmake_minimum_required(VERSION 3.20)
project(RealTimeWebRTCStreaming VERSION 0.7.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_TESTING "Build unit tests" ON)
include(FetchContent)

# Including ASIO
find_package(Threads REQUIRED)
find_path(ASIO_INCLUDE_DIR asio.hpp HINTS /opt/homebrew/include /usr/local/include REQUIRED)

add_library(asio_lib INTERFACE)
add_library(asio::asio ALIAS asio_lib)

target_compile_features(asio_lib INTERFACE cxx_std_20)
target_compile_definitions(asio_lib INTERFACE ASIO_STANDALONE)
target_include_directories(asio_lib INTERFACE ${ASIO_INCLUDE_DIR})
target_link_libraries(asio_lib INTERFACE Threads::Threads)

set(NO_EXAMPLES ON)
set(NO_TESTS ON)
set(PREFER_SYSTEM_LIB OFF)

FetchContent_Declare(
    libdatachannel
    GIT_REPOSITORY https://github.com/paullouisageneau/libdatachannel.git
    GIT_TAG v0.25.0
)
FetchContent_MakeAvailable(libdatachannel)

add_library(realtimewebrtcstreaming_core SHARED
    src/rtp/rtp_parser.cpp
    src/network/udp_receiver.cpp
    src/memory/packet_pool.cpp
    src/buffering/jitter_buffer.cpp
    src/buffering/missing_packet_tracker.cpp
    src/buffering/frame_scanner.cpp
    src/codec/h264_depacketizer.cpp
)
add_library(realtimewebrtcstreaming::core ALIAS realtimewebrtcstreaming_core)

target_compile_features(realtimewebrtcstreaming_core PUBLIC cxx_std_20)
target_include_directories(realtimewebrtcstreaming_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(realtimewebrtcstreaming_core PUBLIC
    asio::asio
)

add_executable(server_main apps/server_main.cpp)
target_link_libraries(server_main PRIVATE
    realtimewebrtcstreaming::core
)

add_library(realtimewebrtcstreaming_webrtc SHARED 
    src/webrtc/webrtc_transport.cpp
    src/webrtc/webrtc_session.cpp
    src/webrtc/session_manager.cpp
)
add_library(realtimewebrtcstreaming::webrtc ALIAS realtimewebrtcstreaming_webrtc)

target_compile_features(realtimewebrtcstreaming_webrtc PUBLIC cxx_std_20)
target_include_directories(realtimewebrtcstreaming_webrtc PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(realtimewebrtcstreaming_webrtc PRIVATE
    LibDataChannel::LibDataChannel
)

if(BUILD_TESTING)
    enable_testing()
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(googletest)
    add_subdirectory(tests)
endif()