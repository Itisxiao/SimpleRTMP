
#pragma once

#include "../net/TcpClient.h"
#include "RtmpHandshake.h"
#include "RtmpChunkDecoder.h"
#include <string>

class RtmpClient {
public:
    bool connect(const std::string& host, int port);

private:
    TcpClient tcpClient_;
    RtmpHandshake handshake_;
    RtmpChunkDecoder decoder_;

    bool sendConnect();
    bool waitConnectResult();
};
