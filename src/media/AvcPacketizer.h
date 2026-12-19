#pragma once

#include "H264Parser.h"
#include <cstdint>
#include <vector>

class AvcPacketizer
{
public:
    bool setConfiguration(const std::vector<uint8_t> &sps, const std::vector<uint8_t> &pps);
    const H264SpsInfo &info() const { return info_; }
    std::vector<uint8_t> sequenceHeader() const;
    std::vector<uint8_t> naluPacket(const std::vector<uint8_t> &nalu, bool keyFrame) const;

    std::vector<uint8_t> framePacket(const std::vector<std::vector<uint8_t>>& nalus, bool keyFrame) const;

private:
    std::vector<uint8_t> sps_, pps_;
    H264SpsInfo info_{};
};
