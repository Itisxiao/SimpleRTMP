#include "FlvReader.h"

#include <array>

namespace {
bool readExact(std::ifstream& file, uint8_t* data, size_t size) {
    file.read(reinterpret_cast<char*>(data), static_cast<std::streamsize>(size));
    return file.gcount() == static_cast<std::streamsize>(size);
}

uint32_t be24(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 16) |
           (static_cast<uint32_t>(p[1]) << 8) | p[2];
}
}

bool FlvReader::open(const std::string& path) {
    error_.clear();
    file_.open(path, std::ios::binary);
    if (!file_) {
        error_ = "cannot open file";
        return false;
    }

    std::array<uint8_t, 9> header{};
    if (!readExact(file_, header.data(), header.size())) {
        error_ = "truncated FLV header";
        return false;
    }
    if (header[0] != 'F' || header[1] != 'L' || header[2] != 'V' || header[3] != 1) {
        error_ = "invalid FLV signature or version";
        return false;
    }
    const uint32_t offset = (static_cast<uint32_t>(header[5]) << 24) |
                            (static_cast<uint32_t>(header[6]) << 16) |
                            (static_cast<uint32_t>(header[7]) << 8) | header[8];
    if (offset < header.size()) {
        error_ = "invalid FLV data offset";
        return false;
    }
    file_.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
    std::array<uint8_t, 4> previous{};
    if (!readExact(file_, previous.data(), previous.size()) || be24(previous.data()) != 0) {
        error_ = "missing initial PreviousTagSize0";
        return false;
    }
    return true;
}

bool FlvReader::readNext(FlvTag& tag) {
    tag.hasVideoHeader = false;
    tag.payload.clear();
    std::array<uint8_t, 11> header{};
    file_.read(reinterpret_cast<char*>(header.data()), header.size());
    if (file_.gcount() == 0 && file_.eof()) return false;
    if (file_.gcount() != static_cast<std::streamsize>(header.size())) {
        error_ = "truncated tag header";
        return false;
    }
    tag.type = header[0] & 0x1f;
    tag.dataSize = be24(header.data() + 1);
    tag.timestamp = be24(header.data() + 4) | (static_cast<uint32_t>(header[7]) << 24);
    tag.streamId = be24(header.data() + 8);
    tag.payload.resize(tag.dataSize);
    if (tag.dataSize > 0 && !readExact(file_, tag.payload.data(), tag.payload.size())) {
        error_ = "truncated tag payload";
        return false;
    }
    if (tag.type == 9 && tag.dataSize >= 5) {
        tag.frameType = tag.payload[0] >> 4;
        tag.avcPacketType = tag.payload[1];
        uint32_t cts = be24(tag.payload.data() + 2);
        tag.compositionTime = (cts & 0x800000) ? static_cast<int32_t>(cts | 0xff000000) : static_cast<int32_t>(cts);
        tag.hasVideoHeader = true;
    }
    std::array<uint8_t, 4> previous{};
    if (!file_ || !readExact(file_, previous.data(), previous.size())) {
        error_ = "truncated tag payload or PreviousTagSize";
        return false;
    }
    const uint32_t previousSize = (static_cast<uint32_t>(previous[0]) << 24) |
                                 (static_cast<uint32_t>(previous[1]) << 16) |
                                 (static_cast<uint32_t>(previous[2]) << 8) | previous[3];
    if (previousSize != 11 + tag.dataSize) {
        error_ = "PreviousTagSize does not match tag size";
        return false;
    }
    return true;
}
