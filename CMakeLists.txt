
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
)

target_include_directories(SimpleRTMP PRIVATE
    src
)
