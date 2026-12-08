
#pragma once

#include <cstdint>
#include <vector>
#include <algorithm>

struct RtmpMessage {
    uint32_t chunkStreamId = 0;
    uint32_t timestamp = 0;
    uint32_t messageStreamId = 0;
    uint8_t messageTypeId = 0;

    std::vector<uint8_t> body;
};

class RtmpMessageBuilder {
public:
    static void append24BE(
        std::vector<uint8_t>& out,
        uint32_t value
    ) {
        out.push_back((value >> 16) & 0xFF);
        out.push_back((value >> 8) & 0xFF);
        out.push_back(value & 0xFF);
    }

    static void append32LE(
        std::vector<uint8_t>& out,
        uint32_t value
    ) {
        out.push_back(value & 0xFF);
        out.push_back((value >> 8) & 0xFF);
        out.push_back((value >> 16) & 0xFF);
        out.push_back((value >> 24) & 0xFF);
    }

    static std::vector<uint8_t> makeCommand(
        const std::vector<uint8_t>& body,
        uint32_t messageStreamId = 0
    ) {
        constexpr size_t CHUNK_SIZE = 128;

        if (body.size() > 0xFFFFFF) {
            return {};
        }

        std::vector<uint8_t> packet;

        // First Chunk: fmt=0, csid=3
        packet.push_back(0x03);

        // Message Header
        append24BE(packet, 0); // Timestamp
        append24BE(
            packet,
            static_cast<uint32_t>(body.size())
        );

        packet.push_back(20); // AMF0 Command Message

        // Message Stream ID: little-endian
        append32LE(packet, messageStreamId);

        // First chunk payload
        size_t offset = 0;
        size_t firstSize = std::min(
            CHUNK_SIZE,
            body.size()
        );

        packet.insert(
            packet.end(),
            body.begin(),
            body.begin() + firstSize
        );

        offset += firstSize;

        // Continuation Chunks: fmt=3, csid=3
        while (offset < body.size()) {

            packet.push_back(0xC3);

            size_t count = std::min(
                CHUNK_SIZE,
                body.size() - offset
            );

            packet.insert(
                packet.end(),
                body.begin() + offset,
                body.begin() + offset + count
            );

            offset += count;
        }

        return packet;
    }

    static std::vector<uint8_t> makeVideo(const std::vector<uint8_t>& body,
                                           uint32_t messageStreamId,
                                           uint32_t timestamp) {
        constexpr size_t chunkSize=128;
        if(body.size()>0xFFFFFF)return {};
        std::vector<uint8_t> out{0x06}; // fmt=0, CSID=6 (video)
        append24BE(out,timestamp);
        append24BE(out,static_cast<uint32_t>(body.size()));
        out.push_back(9);
        append32LE(out,messageStreamId);
        size_t offset=0;
        while(offset<body.size()){
            size_t count=std::min(chunkSize,body.size()-offset);
            if(offset)out.push_back(0xC6);
            out.insert(out.end(),body.begin()+offset,body.begin()+offset+count);offset+=count;
        }
        return out;
    }

    static std::vector<uint8_t> makeAudio(const std::vector<uint8_t>& body,
                                           uint32_t messageStreamId,
                                           uint32_t timestamp) {
        constexpr size_t chunkSize = 128;
        if (body.size() > 0xFFFFFF) return {};
        std::vector<uint8_t> out{0x04}; // fmt=0, CSID=4 (audio)
        append24BE(out, timestamp);
        append24BE(out, static_cast<uint32_t>(body.size()));
        out.push_back(8); // Audio message
        append32LE(out, messageStreamId);
        size_t offset = 0;
        while (offset < body.size()) {
            const size_t count = std::min(chunkSize, body.size() - offset);
            if (offset) out.push_back(0xC4);
            out.insert(out.end(), body.begin() + offset, body.begin() + offset + count);
            offset += count;
        }
        return out;
    }
};
