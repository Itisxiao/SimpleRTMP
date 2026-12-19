#include "H264Parser.h"

namespace
{
  class Bits
  {
  public:
    explicit Bits(const std::vector<uint8_t> &n) : b(n)
    {
      for (size_t i = 1; i < n.size(); ++i)
      {
        if (i >= 2 && n[i] == 3 && n[i - 1] == 0 && n[i - 2] == 0)
          continue;
        data.push_back(n[i]);
      }
    }
    bool bit(uint32_t &v)
    {
      if (pos >= data.size() * 8)
        return false;
      v = (data[pos / 8] >> (7 - pos % 8)) & 1;
      ++pos;
      return true;
    }
    bool bits(unsigned n, uint32_t &v)
    {
      v = 0;
      for (unsigned i = 0; i < n; ++i)
      {
        uint32_t x;
        if (!bit(x))
          return false;
        v = (v << 1) | x;
      }
      return true;
    }
    bool ue(uint32_t &v)
    {
      unsigned z = 0;
      uint32_t x;
      while (true)
      {
        if (!bit(x))
          return false;
        if (x)
          break;
        if (++z > 31)
          return false;
      }
      uint32_t suffix = 0;
      if (z && !bits(z, suffix))
        return false;
      v = ((uint32_t(1) << z) - 1) + suffix;
      return true;
    }
    bool se(int32_t &v)
    {
      uint32_t x;
      if (!ue(x))
        return false;
      v = (x & 1) ? int32_t((x + 1) / 2) : -int32_t(x / 2);
      return true;
    }

  private:
    const std::vector<uint8_t> &b;
    std::vector<uint8_t> data;
    size_t pos = 0;
  };
  bool skipScaling(Bits &b, unsigned count)
  {
    for (unsigned i = 0; i < count; ++i)
    {
      uint32_t present;
      if (!b.bit(present))
        return false;
      if (present)
      {
        int32_t last = 8, next = 8;
        unsigned size = i < 6 ? 16 : 64;
        for (unsigned j = 0; j < size; ++j)
        {
          if (next)
          {
            int32_t delta;
            if (!b.se(delta))
              return false;
            next = (last + delta + 256) % 256;
          }
          last = next ? next : last;
        }
      }
    }
    return true;
  }
}
bool H264Parser::parseSps(const std::vector<uint8_t> &nalu, H264SpsInfo &out)
{
  if (nalu.size() < 4 || (nalu[0] & 31) != 7)
    return false;
  Bits b(nalu);
  uint32_t profile, compat, level, id;
  if (!b.bits(8, profile) || !b.bits(8, compat) || !b.bits(8, level) || !b.ue(id))
    return false;
  uint32_t chroma = 1, separate = 0;
  if (profile == 100 || profile == 110 || profile == 122 || profile == 244 || profile == 44 || profile == 83 || profile == 86 || profile == 118 || profile == 128 || profile == 138 || profile == 139 || profile == 134 || profile == 135)
  {
    if (!b.ue(chroma))
      return false;
    if (chroma == 3 && !b.bit(separate))
      return false;
    uint32_t x;
    if (!b.ue(x) || !b.ue(x) || !b.bit(x) || !b.bit(x))
      return false;
    if (x && !skipScaling(b, chroma == 3 ? 12 : 8))
      return false;
  }
  uint32_t x, logFrame, poc;
  if (!b.ue(x) || !b.ue(logFrame) || !b.ue(poc))
    return false;
  if (poc == 0)
  {
    if (!b.ue(x))
      return false;
  }
  else if (poc == 1)
  {
    uint32_t flag;
    int32_t s;
    if (!b.bit(flag) || !b.se(s) || !b.se(s) || !b.ue(x) || x > 256)
      return false;
    for (uint32_t i = 0; i < x; ++i)
      if (!b.se(s))
        return false;
  }
  else if (poc > 2)
    return false;
  uint32_t refs, gap, w, h, frameOnly, crop;
  if (!b.ue(refs) || !b.bit(gap) || !b.ue(w) || !b.ue(h) || !b.bit(frameOnly))
    return false;
  if (!frameOnly && !b.bit(x))
    return false;
  if (!b.bit(x) || !b.bit(crop))
    return false;
  uint32_t l = 0, r = 0, t = 0, bt = 0;
  if (crop && (!b.ue(l) || !b.ue(r) || !b.ue(t) || !b.ue(bt)))
    return false;
  uint32_t subW = (chroma == 3 ? 1 : 2), subH = (chroma == 1 ? 2 : 1);
  uint32_t cropX = chroma == 0 ? 1 : subW, cropY = (chroma == 0 ? 2 : subH) * (2 - frameOnly);
  // Read the initial VUI fields through timing_info, when present.
  uint32_t vui = 0, flag = 0, value = 0;
  out.fpsNum = 0;
  out.fpsDen = 1;
  if (!b.bit(vui)) return false;
  if (vui) {
    if (!b.bit(flag)) return false;
    if (flag) {
      if (!b.bits(8, value)) return false;
      if (value == 255 && (!b.bits(16, value) || !b.bits(16, value))) return false;
    }
    if (!b.bit(flag)) return false;
    if (flag && !b.bit(value)) return false;
    if (!b.bit(flag)) return false;
    if (flag) {
      uint32_t colour;
      if (!b.bits(3, value) || !b.bit(value) || !b.bit(colour)) return false;
      if (colour && (!b.bits(8, value) || !b.bits(8, value) || !b.bits(8, value))) return false;
    }
    if (!b.bit(flag)) return false;
    if (flag && (!b.ue(value) || !b.ue(value))) return false;
    if (!b.bit(flag)) return false;
    if (flag) {
      uint32_t units, scale, fixed;
      if (!b.bits(32, units) || !b.bits(32, scale) || !b.bit(fixed)) return false;
      if (units && scale && units <= 0x7fffffffU) {
        out.fpsNum = scale;
        out.fpsDen = units * 2;
      }
    }
  }
  out.width = (w + 1) * 16 - (l + r) * cropX;
  out.height = (2 - frameOnly) * (h + 1) * 16 - (t + bt) * cropY;
  out.profile = profile;
  out.compatibility = compat;
  out.level = level;
  return true;
}
