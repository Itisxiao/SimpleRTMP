#pragma once
#include <cstdint>
#include <vector>
class FlvVideo
{
public:
    static std::vector<uint8_t> makeMessage(const std::vector<uint8_t> &avcPayload);
};
