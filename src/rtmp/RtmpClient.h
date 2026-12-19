
#pragma once

#include "../net/TcpClient.h"
#include "RtmpHandshake.h"
#include "RtmpChunkDecoder.h"
#include <string>
#include <vector>

class RtmpClient {
public:
    bool connect(const std::string& host, int port,
                 const std::string& streamName = "livestream",
                 const std::string& app = "live");
    bool publishH264File(const std::string& path, uint32_t fpsNum = 0, uint32_t fpsDen = 1);
    bool publishFlvFile(const std::string& path);

private:
    TcpClient tcpClient_;
    RtmpHandshake handshake_;
    RtmpChunkDecoder decoder_;

    bool sendConnect();
    bool waitConnectResult();
    bool createStreamAndPublish(const std::string& streamName);
    bool waitCreateStreamResult(uint32_t& streamId);
    bool waitPublishStart();
    std::string app_, tcUrl_;
    uint32_t streamId_ = 0;
};
