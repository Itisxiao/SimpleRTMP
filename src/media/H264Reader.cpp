#include "H264Reader.h"
#include <fstream>

namespace
{
    size_t startCodeAt(const std::vector<uint8_t> &b, size_t p)
    {
        if (p + 3 <= b.size() && b[p] == 0 && b[p + 1] == 0 && b[p + 2] == 1)
            return 3;
        if (p + 4 <= b.size() && b[p] == 0 && b[p + 1] == 0 && b[p + 2] == 0 && b[p + 3] == 1)
            return 4;
        return 0;
    }
}
bool H264Reader::open(const std::string &path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    bytes_.assign(std::istreambuf_iterator<char>(in), {});
    cursor_ = 0;
    return !bytes_.empty();
}
bool H264Reader::readNext(std::vector<uint8_t> &nalu)
{
    nalu.clear();
    size_t begin = cursor_;
    while (begin < bytes_.size() && !startCodeAt(bytes_, begin))
        ++begin;
    if (begin == bytes_.size())
    {
        cursor_ = begin;
        return false;
    }
    begin += startCodeAt(bytes_, begin);
    size_t end = begin;
    while (end < bytes_.size() && !startCodeAt(bytes_, end))
        ++end;
    while (end > begin && bytes_[end - 1] == 0)
        --end;
    nalu.assign(bytes_.begin() + begin, bytes_.begin() + end);
    cursor_ = end;
    // Skip Annex B zero_byte/trailing_zero_8bits before the next prefix.
    while (cursor_ < bytes_.size() && bytes_[cursor_] == 0 && !startCodeAt(bytes_, cursor_))
        ++cursor_;
    return !nalu.empty();
}
void H264Reader::rewind() { cursor_ = 0; }
