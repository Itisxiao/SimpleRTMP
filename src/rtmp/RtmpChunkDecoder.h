
#pragma once

#include "RtmpMessage.h"

#include <cstdint>
#include <vector>
#include <deque>
#include <unordered_map>

class RtmpChunkDecoder {
public:
    void feed(const uint8_t* data, size_t size);

    bool popMessage(RtmpMessage& message);

private:
    struct ChunkStreamState {

        // 上一条消息的 Header 信息
        bool hasHeader = false;

        uint32_t timestamp = 0;
        uint32_t timestampDelta = 0;

        uint32_t messageLength = 0;
        uint32_t messageStreamId = 0;

        uint8_t messageTypeId = 0;

        bool extendedTimestamp = false;
        uint32_t extendedTimestampValue = 0;

        // 当前正在组装的消息
        RtmpMessage currentMessage;
        bool assembling = false;
    };

    std::vector<uint8_t> buffer_;

    std::deque<RtmpMessage> messages_;

    std::unordered_map<uint32_t, ChunkStreamState> streams_;

    uint32_t inboundChunkSize_ = 128;

    void parse();
};
