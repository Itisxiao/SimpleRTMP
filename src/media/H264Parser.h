#pragma once
#include <cstdint>
#include <vector>

struct H264SpsInfo
{
    uint32_t width = 0, height = 0, fpsNum = 0, fpsDen = 1;
    uint8_t profile = 0, compatibility = 0, level = 0;
};
class H264Parser
{
public:
    static bool parseSps(const std::vector<uint8_t> &nalu, H264SpsInfo &info);
};
