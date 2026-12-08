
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
