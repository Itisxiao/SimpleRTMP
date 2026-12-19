#pragma once
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

class H264Reader {
public:
    bool open(const std::string& path);
    bool readNext(std::vector<uint8_t>& nalu);
    void rewind();
    bool hasError() const { return error_; }
private:
    std::ifstream stream_;
    bool prefixReady_ = false;
    bool error_ = false;
};
