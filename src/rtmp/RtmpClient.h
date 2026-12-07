
#pragma once

#include "../net/TcpClient.h"
#include "RtmpHandshake.h"
#include "RtmpChunkDecoder.h"
#include <string>

class RtmpClient {
public:
    bool connect(const std::string& host, int port,
                 const std::string& streamName = "livestream");

private:
    TcpClient tcpClient_;
    RtmpHandshake handshake_;
    RtmpChunkDecoder decoder_;

    bool sendConnect();
    bool waitConnectResult();
    bool createStreamAndPublish(const std::string& streamName);
    bool waitCreateStreamResult(uint32_t& streamId);
    bool waitPublishStart();
};
