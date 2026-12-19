
cmake_minimum_required(VERSION 3.20)

project(SimpleRTMP LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(SimpleRTMP
    src/main.cpp
    src/net/TcpClient.cpp
    src/rtmp/RtmpHandshake.cpp
    src/rtmp/RtmpClient.cpp
    src/rtmp/RtmpUrl.cpp
    src/rtmp/RtmpCommand.cpp
    src/rtmp/RtmpChunkDecoder.cpp
    src/media/H264Reader.cpp
    src/media/H264Parser.cpp
    src/media/AvcPacketizer.cpp
    src/media/FlvVideo.cpp
    src/media/FlvReader.cpp
)

add_executable(FlvInspect
    src/flv_inspect.cpp
    src/media/FlvReader.cpp
)

target_include_directories(FlvInspect PRIVATE
    src
)

target_include_directories(SimpleRTMP PRIVATE
    src
)

include(CTest)
if(BUILD_TESTING)
    add_executable(MediaTests
        tests/media_tests.cpp
        src/rtmp/RtmpUrl.cpp
        src/media/H264Reader.cpp
        src/media/H264Parser.cpp
        src/media/AvcPacketizer.cpp
        src/media/FlvReader.cpp
    )
    target_include_directories(MediaTests PRIVATE src)
    target_compile_definitions(MediaTests PRIVATE SAMPLE_H264="${CMAKE_CURRENT_SOURCE_DIR}/src/media/test.h264")
    add_test(NAME media COMMAND MediaTests)
    add_test(NAME cli_help COMMAND SimpleRTMP --help)
    add_test(NAME cli_invalid_port COMMAND SimpleRTMP --port 70000)
    set_tests_properties(cli_invalid_port PROPERTIES WILL_FAIL TRUE)
    add_test(NAME cli_url_conflict COMMAND SimpleRTMP --url rtmp://localhost/live/test --host localhost)
    add_test(NAME cli_invalid_url COMMAND SimpleRTMP --url rtmp://localhost:0/live/test)
    set_tests_properties(cli_url_conflict cli_invalid_url PROPERTIES WILL_FAIL TRUE)
endif()
