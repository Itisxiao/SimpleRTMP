
#pragma once

#include "../net/TcpClient.h"

#include <array>
#include <cstdint>

class RtmpHandshake {
public:
    bool perform(TcpClient& client);

private:
    static constexpr size_t HANDSHAKE_SIZE = 1536;

    using HandshakeBlock =
        std::array<uint8_t, HANDSHAKE_SIZE>;

    HandshakeBlock s1_{};
    HandshakeBlock c1_{};

    uint32_t s1ReceivedTime_ = 0;

    bool receiveS0S1(TcpClient& client);
    bool receiveS2(TcpClient& client);
    bool sendC0C1(TcpClient& client);
    bool receiveS0S1S2(TcpClient& client);
    bool sendC2(TcpClient& client);
};
