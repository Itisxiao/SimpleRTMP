#pragma once

#include <cstdint>
#include <fstream>
#include <string>

struct FlvTag {
    uint8_t type = 0;
    uint32_t dataSize = 0;
    uint32_t timestamp = 0;
    uint32_t streamId = 0;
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
