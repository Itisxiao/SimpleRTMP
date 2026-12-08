#include "media/FlvReader.h"

#include <iostream>

namespace {
uint16_t be16(const uint8_t* p) { return (static_cast<uint16_t>(p[0]) << 8) | p[1]; }
uint32_t be32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) | p[3];
}
const char* naluName(uint8_t type) {
    switch (type) {
        case 1: return "non-IDR"; case 5: return "IDR"; case 6: return "SEI";
        case 7: return "SPS"; case 8: return "PPS"; case 9: return "AUD";
        default: return "other";
    }
}
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: FlvInspect <file.flv>\n";
        return 2;
    }
    FlvReader reader;
    if (!reader.open(argv[1])) {
        std::cerr << "FLV open failed: " << reader.error() << '\n';
        return 1;
    }
    FlvTag tag;
    uint64_t index = 0;
    unsigned configuredLengthBytes = 4;
    while (reader.readNext(tag)) {
        std::cout << "tag=" << index++ << " type=" << static_cast<unsigned>(tag.type)
                  << " dataSize=" << tag.dataSize << " timestamp=" << tag.timestamp
                  << "ms streamId=" << tag.streamId;
        if (tag.hasVideoHeader) {
            std::cout << " frameType=" << static_cast<unsigned>(tag.frameType)
                      << " avcPacketType=" << static_cast<unsigned>(tag.avcPacketType)
                      << " compositionTime=" << tag.compositionTime << "ms";
        }
        std::cout << '\n';
        if (tag.hasVideoHeader && tag.avcPacketType == 0 && tag.payload.size() >= 10) {
            const auto& p = tag.payload;
            size_t pos = 5;
            configuredLengthBytes = (p[pos++] & 3) + 1;
            const unsigned spsCount = p[pos++] & 0x1f;
            std::cout << "  AVCDecoderConfigurationRecord: NALU length field=" << configuredLengthBytes << " bytes\n";
            bool valid = true;
            for (unsigned i = 0; i < spsCount && valid; ++i) {
                if (pos + 2 > p.size()) { valid = false; break; }
                uint16_t size = be16(p.data() + pos); pos += 2;
                if (pos + size > p.size()) { valid = false; break; }
                std::cout << "  SPS size=" << size << "\n"; pos += size;
            }
            if (valid && pos < p.size()) {
                const unsigned ppsCount = p[pos++];
                for (unsigned i = 0; i < ppsCount && valid; ++i) {
                    if (pos + 2 > p.size()) { valid = false; break; }
                    uint16_t size = be16(p.data() + pos); pos += 2;
                    if (pos + size > p.size()) { valid = false; break; }
                    std::cout << "  PPS size=" << size << "\n"; pos += size;
                }
            }
            if (!valid) std::cout << "  malformed AVC configuration record\n";
        } else if (tag.hasVideoHeader && tag.avcPacketType == 1) {
            const auto& p = tag.payload;
            size_t pos = 5;
            const unsigned lengthBytes = configuredLengthBytes;
            size_t count = 0;
            bool valid = true;
            while (pos < p.size()) {
                if (pos + lengthBytes > p.size()) { valid = false; break; }
                uint32_t size = 0;
                for (unsigned i = 0; i < lengthBytes; ++i) size = (size << 8) | p[pos++];
                if (size == 0 || pos + size > p.size()) { valid = false; break; }
                const uint8_t type = p[pos] & 0x1f;
                std::cout << "  NALU " << count++ << " size=" << size << " type=" << static_cast<unsigned>(type)
                          << " (" << naluName(type) << ")\n";
                pos += size;
            }
            if (!valid) std::cout << "  malformed NALU payload (length field=" << lengthBytes << ")\n";
        }
    }
    if (!reader.error().empty()) {
        std::cerr << "FLV parse failed: " << reader.error() << '\n';
        return 1;
    }
    return 0;
}
