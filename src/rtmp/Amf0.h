
#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>


class Amf0 {
public:
    using Buffer = std::vector<uint8_t>;

    // AMF0 String
    static void writeString(Buffer& out, const std::string& value) {
        out.push_back(0x02);

        uint16_t len = static_cast<uint16_t>(value.size());

        out.push_back((len >> 8) & 0xFF);
        out.push_back(len & 0xFF);

        out.insert(out.end(), value.begin(), value.end());
    }

    // AMF0 Number
    static void writeNumber(Buffer& out, double value) {
        out.push_back(0x00);

        uint64_t bits = 0;
        static_assert(sizeof(bits) == sizeof(value));
        std::memcpy(&bits, &value, sizeof(bits));

        for (int i = 7; i >= 0; --i) {
            out.push_back(
                static_cast<uint8_t>((bits >> (i * 8)) & 0xFF)
            );
        }
    }

    // AMF0 Boolean
    static void writeBoolean(Buffer& out, bool value) {
        out.push_back(0x01);
        out.push_back(value ? 1 : 0);
    }

    // Object Property Name
    static void writePropertyName(
        Buffer& out,
        const std::string& name
    ) {
        uint16_t len = static_cast<uint16_t>(name.size());

        out.push_back((len >> 8) & 0xFF);
        out.push_back(len & 0xFF);

        out.insert(out.end(), name.begin(), name.end());
    }

    // Object End
    static void writeObjectEnd(Buffer& out) {
        out.push_back(0x00);
        out.push_back(0x00);
        out.push_back(0x09);
    }

    // ------------------------------------
    // 读取 AMF0 String
    // ------------------------------------
   static  bool readString(
        const std::vector<uint8_t>& data,
        size_t& pos,
        std::string& value
    ) {
        // Marker(1) + Length(2)
        if (pos > data.size() || data.size() - pos < 3) {
            return false;
        }

        // AMF0 String Marker = 0x02
        if (data[pos] != 0x02) {
            return false;
        }

        // 读取字符串长度（大端序）
        uint16_t length =
            (static_cast<uint16_t>(data[pos + 1]) << 8) |
            static_cast<uint16_t>(data[pos + 2]);

        pos += 3;

        // 检查剩余数据是否足够
        if (data.size() - pos < length) {
            return false;
        }

        value.assign(
            reinterpret_cast<const char*>(data.data() + pos),
            length
        );

        pos += length;

        return true;
    }


    // ------------------------------------
    // 读取 AMF0 Number
    // ------------------------------------
    static bool readNumber(
        const std::vector<uint8_t>& data,
        size_t& pos,
        double& value
    ) {
        // Marker(1) + Number(8)
        if (pos > data.size() || data.size() - pos < 9) {
            return false;
        }

        // AMF0 Number Marker = 0x00
        if (data[pos] != 0x00) {
            return false;
        }

        uint64_t bits = 0;

        // 网络字节序（大端序）
        for (int i = 0; i < 8; ++i) {
            bits = (bits << 8) | data[pos + 1 + i];
        }

        // 将 IEEE 754 位模式还原为 double
        static_assert(sizeof(double) == sizeof(uint64_t));

        std::memcpy(
            &value,
            &bits,
            sizeof(value)
        );

        pos += 9;

        return true;
    }


    // ------------------------------------
    // 查找字节数据中是否包含指定字符串
    // ------------------------------------
    static bool containsText(
        const std::vector<uint8_t>& data,
        const std::string& text
    ) {
        if (text.empty()) {
            return true;
        }

        if (data.size() < text.size()) {
            return false;
        }

        auto it = std::search(
            data.begin(),
            data.end(),
            text.begin(),
            text.end()
        );

        return it != data.end();
    }
    

};
