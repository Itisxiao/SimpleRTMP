#include "AvcPacketizer.h"

bool AvcPacketizer::setConfiguration(const std::vector<uint8_t> &sps, const std::vector<uint8_t> &pps)
{
    if (sps.size() < 4 || pps.empty() || (sps[0] & 31) != 7 || (pps[0] & 31) != 8 || !H264Parser::parseSps(sps, info_))
        return false;
    sps_ = sps;
    pps_ = pps;
    return true;
}
std::vector<uint8_t> AvcPacketizer::sequenceHeader() const
{
    std::vector<uint8_t> o;
    if (sps_.empty() || pps_.empty() || sps_.size() > 65535 || pps_.size() > 65535)
        return o;
    o = {0x17, 0, 0, 0, 0, 1, sps_[1], sps_[2], sps_[3], 0xff, 0xe1, static_cast<uint8_t>(sps_.size() >> 8), static_cast<uint8_t>(sps_.size())};
    o.insert(o.end(), sps_.begin(), sps_.end());
    o.push_back(1);
    o.push_back(pps_.size() >> 8);
    o.push_back(pps_.size());
    o.insert(o.end(), pps_.begin(), pps_.end());
    return o;
}
std::vector<uint8_t> AvcPacketizer::naluPacket(const std::vector<uint8_t> &nalu, bool keyFrame) const
{
    std::vector<uint8_t> o;
    if (nalu.empty() || nalu.size() > 0xffffffffU)
        return o;
    o = {static_cast<uint8_t>(keyFrame ? 0x17 : 0x27), 1, 0, 0, 0};
    uint32_t n = nalu.size();
    o.push_back(n >> 24);
    o.push_back(n >> 16);
    o.push_back(n >> 8);
    o.push_back(n);
    o.insert(o.end(), nalu.begin(), nalu.end());
    return o;
}

std::vector<uint8_t> AvcPacketizer::framePacket(const std::vector<std::vector<uint8_t>>& nalus, bool keyFrame) const
{
    if (nalus.empty()) return {};
    std::vector<uint8_t> out = {static_cast<uint8_t>(keyFrame ? 0x17 : 0x27), 1, 0, 0, 0};
    for (const auto& nalu : nalus) {
        if (nalu.empty() || nalu.size() > 0xffffffffU) return {};
        uint32_t size = static_cast<uint32_t>(nalu.size());
        out.push_back(size >> 24);
        out.push_back(size >> 16);
        out.push_back(size >> 8);
        out.push_back(size);
        out.insert(out.end(), nalu.begin(), nalu.end());
    }
    return out;
}
