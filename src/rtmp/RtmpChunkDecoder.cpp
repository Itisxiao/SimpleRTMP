
#include "RtmpChunkDecoder.h"

#include <algorithm>
#include <iostream>
#include <limits>
#include <utility>

namespace {

// 读取 24 位大端整数
uint32_t readU24BE(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 16) |
           (static_cast<uint32_t>(p[1]) << 8) |
           static_cast<uint32_t>(p[2]);
}

// 读取 32 位大端整数
uint32_t readU32BE(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

// 读取 32 位小端整数
uint32_t readU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

} // namespace


void RtmpChunkDecoder::feed(
    const uint8_t* data,
    size_t size
) {
    if (data == nullptr || size == 0) {
        return;
    }

    buffer_.insert(
        buffer_.end(),
        data,
        data + size
    );

    parse();
}


bool RtmpChunkDecoder::popMessage(RtmpMessage& message) {

    if (messages_.empty()) {
        return false;
    }

    message = std::move(messages_.front());
    messages_.pop_front();

    return true;
}


void RtmpChunkDecoder::parse() {

    size_t pos = 0;

    while (pos < buffer_.size()) {

        size_t chunkStart = pos;

        // --------------------------------
        // 1. Basic Header
        // --------------------------------

        if (pos >= buffer_.size()) {
            break;
        }

        uint8_t basicHeader = buffer_[pos++];

        uint8_t fmt = basicHeader >> 6;
        uint32_t csid = basicHeader & 0x3F;

        // CSID 扩展格式 1
        if (csid == 0) {

            if (pos + 1 > buffer_.size()) {
                pos = chunkStart;
                break;
            }

            csid = 64 + buffer_[pos++];
        }

        // CSID 扩展格式 2
        else if (csid == 1) {

            if (pos + 2 > buffer_.size()) {
                pos = chunkStart;
                break;
            }

            csid = 64 +
                   buffer_[pos] +
                   (static_cast<uint32_t>(buffer_[pos + 1]) << 8);

            pos += 2;
        }

        // 每个 CSID 都有独立的状态
        auto& state = streams_[csid];

        // 临时复制状态，避免半个 Chunk 到达时破坏状态
        ChunkStreamState next = state;

        uint32_t timestampField = 0;
        bool hasExtendedTimestamp = false;

        // --------------------------------
        // 2. Message Header
        // --------------------------------

        if (fmt == 0) {

            if (next.assembling) {
                std::cerr << "RTMP protocol error: "
                          << "new message before previous completed"
                          << std::endl;
                return;
            }

            if (pos + 11 > buffer_.size()) {
                pos = chunkStart;
                break;
            }

            timestampField = readU24BE(&buffer_[pos]);
            pos += 3;

            next.messageLength = readU24BE(&buffer_[pos]);
            pos += 3;

            next.messageTypeId = buffer_[pos++];

            // Message Stream ID 使用小端序
            next.messageStreamId = readU32LE(&buffer_[pos]);
            pos += 4;

            next.timestampDelta = 0;

            if (timestampField == 0xFFFFFF) {
                hasExtendedTimestamp = true;
            }

            next.timestamp = timestampField;
        }

        else if (fmt == 1) {

            if (!next.hasHeader || next.assembling) {
                std::cerr << "Invalid fmt=1 header" << std::endl;
                return;
            }

            if (pos + 7 > buffer_.size()) {
                pos = chunkStart;
                break;
            }

            timestampField = readU24BE(&buffer_[pos]);
            pos += 3;

            next.messageLength = readU24BE(&buffer_[pos]);
            pos += 3;

            next.messageTypeId = buffer_[pos++];

            if (timestampField == 0xFFFFFF) {
                hasExtendedTimestamp = true;
            }

            next.timestampDelta = timestampField;
            // fmt=1、fmt=2 的时间戳是 Delta
            // 如果存在扩展时间戳，此时 timestampDelta 已经更新为扩展值
            if (fmt == 1 || fmt == 2) {
                next.timestamp += next.timestampDelta;
            }
        }

        else if (fmt == 2) {

            if (!next.hasHeader || next.assembling) {
                std::cerr << "Invalid fmt=2 header" << std::endl;
                return;
            }

            if (pos + 3 > buffer_.size()) {
                pos = chunkStart;
                break;
            }

            timestampField = readU24BE(&buffer_[pos]);
            pos += 3;

            if (timestampField == 0xFFFFFF) {
                hasExtendedTimestamp = true;
            }

            next.timestampDelta = timestampField;
            // fmt=1、fmt=2 的时间戳是 Delta
            // 如果存在扩展时间戳，此时 timestampDelta 已经更新为扩展值
            if (fmt == 1 || fmt == 2) {
                next.timestamp += next.timestampDelta;
            }
        }

        else { // fmt == 3

            if (!next.hasHeader) {
                std::cerr << "Invalid fmt=3 header" << std::endl;
                return;
            }

            // fmt=3 可以是上一条消息的续块，
            // 也可以是同一 CSID 上一条消息之后的新消息。
            hasExtendedTimestamp = next.extendedTimestamp;
        }

        // --------------------------------
        // 3. Extended Timestamp
        // --------------------------------

        if (hasExtendedTimestamp) {

            if (pos + 4 > buffer_.size()) {
                pos = chunkStart;
                break;
            }

            uint32_t extendedValue = readU32BE(&buffer_[pos]);
            pos += 4;

            if (fmt == 0) {
                next.timestamp = extendedValue;
            }
            else if (fmt == 1 || fmt == 2) {
                next.timestampDelta = extendedValue;
                next.timestamp += extendedValue;
            }

            // fmt=3 的扩展时间戳是前一个 Header
            // 对应时间戳信息的重复，不再累加。
        }

        // --------------------------------
        // 4. 判断是否开始一条新 Message
        // --------------------------------

        bool newMessage = !next.assembling;

        if (newMessage) {

            if (fmt == 3) {
                next.timestamp += next.timestampDelta;
            }

            next.currentMessage = RtmpMessage{};

            next.currentMessage.chunkStreamId = csid;
            next.currentMessage.timestamp = next.timestamp;
            next.currentMessage.messageStreamId =
                next.messageStreamId;
            next.currentMessage.messageTypeId =
                next.messageTypeId;

            next.currentMessage.body.reserve(
                next.messageLength
            );

            next.assembling = true;
        }

        next.hasHeader = true;
        next.extendedTimestamp = hasExtendedTimestamp;
        next.extendedTimestampValue =
            hasExtendedTimestamp
                ? (fmt == 3
                    ? next.extendedTimestampValue
                    : (fmt == 0
                        ? next.timestamp
                        : next.timestampDelta))
                : 0;

        // --------------------------------
        // 5. Chunk Payload
        // --------------------------------

        size_t receivedPayload =
            next.currentMessage.body.size();

        if (receivedPayload > next.messageLength) {
            std::cerr << "Invalid RTMP message length" << std::endl;
            return;
        }

        size_t remaining =
            next.messageLength - receivedPayload;

        size_t payloadSize = std::min<size_t>(
            inboundChunkSize_,
            remaining
        );

        // 数据还没有接收完整
        if (pos + payloadSize > buffer_.size()) {
            pos = chunkStart;
            break;
        }

        next.currentMessage.body.insert(
            next.currentMessage.body.end(),
            buffer_.begin() + pos,
            buffer_.begin() + pos + payloadSize
        );

        pos += payloadSize;

        // --------------------------------
        // 6. Message 是否组装完成
        // --------------------------------

        if (next.currentMessage.body.size() ==
            next.messageLength) {

            RtmpMessage completed =
                std::move(next.currentMessage);

            next.assembling = false;

            // 保存状态
            state = std::move(next);

            // Set Chunk Size
            if (completed.messageTypeId == 1) {

                if (completed.body.size() != 4) {
                    std::cerr << "Invalid Set Chunk Size"
                              << std::endl;
                    return;
                }

                uint32_t newSize =
                    readU32BE(completed.body.data());

                // 最高位是保留位
                if ((newSize & 0x80000000U) != 0 ||
                    newSize == 0 ||
                    newSize > 0x7FFFFFFFU) {
                    std::cerr << "Invalid inbound chunk size"
                              << std::endl;
                    return;
                }

                inboundChunkSize_ = newSize;

                std::cout << "Inbound Chunk Size: "
                          << inboundChunkSize_
                          << std::endl;
            }

            messages_.push_back(std::move(completed));
        }
        else {
            // 消息尚未组装完成，保存当前状态
            state = std::move(next);
        }
    }

    // 删除已经解析的字节
    if (pos > 0) {
        buffer_.erase(
            buffer_.begin(),
            buffer_.begin() + pos
        );
    }
}
