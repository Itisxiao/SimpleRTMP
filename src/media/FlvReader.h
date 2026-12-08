#pragma once

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

struct FlvTag {
    uint8_t type = 0;
    uint32_t dataSize = 0;
    uint32_t timestamp = 0;
    uint32_t streamId = 0;
    bool hasVideoHeader = false;
    uint8_t frameType = 0;
    uint8_t avcPacketType = 0;
    int32_t compositionTime = 0;
    std::vector<uint8_t> payload;
};

class FlvReader {
public:
    bool open(const std::string& path);
    bool readNext(FlvTag& tag);
    const std::string& error() const { return error_; }

private:
    std::ifstream file_;
    std::string error_;
};
