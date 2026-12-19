#include "H264Reader.h"

bool H264Reader::open(const std::string& path)
{
    stream_.close();
    stream_.clear();
    stream_.open(path, std::ios::binary);
    prefixReady_ = false;
    error_ = false;
    return stream_.is_open();
}

bool H264Reader::readNext(std::vector<uint8_t>& nalu)
{
    nalu.clear();
    if (!stream_.is_open()) return false;
    while (true) {
        size_t zeros = 0;
        char ch;
        if (!prefixReady_) {
            while (stream_.get(ch)) {
                auto byte = static_cast<uint8_t>(ch);
                if (byte == 0) ++zeros;
                else {
                    if (byte == 1 && zeros >= 2) {
                        prefixReady_ = true;
                        break;
                    }
                    zeros = 0;
                }
            }
            if (!prefixReady_) {
                error_ = stream_.bad();
                return false;
            }
        }
        prefixReady_ = false;
        zeros = 0;
        while (stream_.get(ch)) {
            auto byte = static_cast<uint8_t>(ch);
            if (byte == 0) { ++zeros; continue; }
            if (byte == 1 && zeros >= 2) {
                prefixReady_ = true;
                break;
            }
            nalu.insert(nalu.end(), zeros, 0);
            zeros = 0;
            nalu.push_back(byte);
        }
        error_ = stream_.bad();
        if (!nalu.empty()) return true;
        if (!prefixReady_) return false;
    }
}

void H264Reader::rewind()
{
    stream_.clear();
    stream_.seekg(0);
    prefixReady_ = false;
    error_ = !stream_;
}
