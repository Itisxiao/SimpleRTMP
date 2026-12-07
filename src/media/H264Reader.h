#pragma once
#include <cstdint>
#include <string>
#include <vector>

class H264Reader {
public:
    bool open(const std::string& path);
    bool readNext(std::vector<uint8_t>& nalu);
    void rewind();
private:
    std::vector<uint8_t> bytes_;
    size_t cursor_ = 0;
};
