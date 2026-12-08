
#include "RtmpHandshake.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <random>
#include <chrono>

namespace {

void writeTimestamp(uint8_t* buffer, uint32_t value) {
    //转为大端序
    buffer[0] = static_cast<uint8_t>(value >> 24);
    buffer[1] = static_cast<uint8_t>(value >> 16);
    buffer[2] = static_cast<uint8_t>(value >> 8);
    buffer[3] = static_cast<uint8_t>(value);
}

uint32_t currentTimeMs() {
    using namespace std::chrono;
    // 获取自纪元以来的毫秒数
    return static_cast<uint32_t>(
        duration_cast<milliseconds>(
            steady_clock::now().time_since_epoch()
        ).count()
    );
}

void fillRandom(uint8_t* buffer, size_t size) {
    std::random_device rd;

    for (size_t i = 0; i < size; ++i) {
        buffer[i] = static_cast<uint8_t>(rd());
    }
}

}

bool RtmpHandshake::receiveS2(TcpClient& client) {

    HandshakeBlock s2{};

    if (!client.recvData(
        reinterpret_cast<char*>(s2.data()),
        s2.size()
    )) {
        return false;
    }

    // 简单握手：S2 的随机数据应回显 C1
    if (std::memcmp(
        s2.data() + 8,
        c1_.data() + 8,
        1528
    ) != 0) {
        std::cerr << "S2 validation failed" << std::endl;
        return false;
    }

    std::cout << "S2 received and validated" << std::endl;

    return true;
}

bool RtmpHandshake::receiveS0S1(TcpClient& client) {

    uint8_t s0 = 0;

    // 接收 S0
    if (!client.recvData(
        reinterpret_cast<char*>(&s0), 1
    )) {
        return false;
    }

    if (s0 != 0x03) {
        std::cerr << "Unsupported RTMP version" << std::endl;
        return false;
    }

    // 接收 S1
    if (!client.recvData(
        reinterpret_cast<char*>(s1_.data()),
        s1_.size()
    )) {
        return false;
    }

    // 记录读取 S1 的时间
    s1ReceivedTime_ = currentTimeMs();

    std::cout << "S0 + S1 received" << std::endl;

    return true;
}

bool RtmpHandshake::sendC0C1(TcpClient& client) {

    uint8_t c0 = 0x03;

    writeTimestamp(c1_.data(), currentTimeMs());

    std::memset(c1_.data() + 4, 0, 4);

    fillRandom(c1_.data() + 8, 1528);

    if (!client.sendData(
        reinterpret_cast<const char*>(&c0), 1
    )) {
        return false;
    }

    if (!client.sendData(
        reinterpret_cast<const char*>(c1_.data()),
        c1_.size()
    )) {
        return false;
    }

    std::cout << "C0 + C1 sent" << std::endl;

    return true;
}

bool RtmpHandshake::receiveS0S1S2(TcpClient& client) {

    uint8_t s0s1s2[1 + HANDSHAKE_SIZE * 2]{};

    if (!client.recvData(
        reinterpret_cast<char*>(s0s1s2),
        sizeof(s0s1s2)
    )) {
        return false;
    }

    // 检查服务器协议版本
    if (s0s1s2[0] != 0x03) {
        std::cerr << "Unsupported RTMP version" << std::endl;
        return false;
    }

    std::cout << "S0 + S1 + S2 received" << std::endl;

    // 简单握手：验证 S2 中的时间戳和随机数据
    if (std::memcmp(
        s0s1s2 + 1 + HANDSHAKE_SIZE + 8,
        s0s1s2 + 1 + 8,
        1528
    ) != 0) {
        std::cerr << "S2 validation failed" << std::endl;
        return false;
    }

    return true;
}


bool RtmpHandshake::sendC2(TcpClient& client) {

    HandshakeBlock c2{};

    // C2[0..3] = S1[0..3]
    std::memcpy(
        c2.data(),
        s1_.data(),
        4
    );

    // C2[4..7] = 当前时间戳
    writeTimestamp(
        c2.data() + 4,
        s1ReceivedTime_
    );

    // C2[8..1535] = S1[8..1535]
    std::memcpy(
        c2.data() + 8,
        s1_.data() + 8,
        1528
    );

    // 发送完整的 1536 Bytes
    if (!client.sendData(
        reinterpret_cast<const char*>(c2.data()),
        c2.size()
    )) {
        return false;
    }

    std::cout << "C2 sent: "
              << c2.size()
              << " bytes" << std::endl;

    return true;
}


bool RtmpHandshake::perform(TcpClient& client) {

    if (!sendC0C1(client)) {
        return false;
    }

    if (!receiveS0S1(client)) {
        return false;
    }

    if (!sendC2(client)) {
        return false;
    }

    if (!receiveS2(client)) {
        return false;
    }

    std::cout << "RTMP Handshake completed!"
              << std::endl;

    return true;
}
