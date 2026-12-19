
#pragma once

#include <cstdint>
#include <cstring>
#include <algorithm>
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

    // Read a string-valued property from an AMF0 Object or ECMA Array.
    static bool readObjectStringProperty(
        const std::vector<uint8_t>& data,
        size_t& pos,
        const std::string& propertyName,
        std::string& value
    ) {
        if (pos >= data.size()) return false;
        const uint8_t marker = data[pos++];
        if (marker != 0x03 && marker != 0x08) return false;

        uint32_t remaining = 0;
        if (marker == 0x08) {
            if (data.size() - pos < 4) return false;
            remaining = (static_cast<uint32_t>(data[pos]) << 24) |
                        (static_cast<uint32_t>(data[pos + 1]) << 16) |
                        (static_cast<uint32_t>(data[pos + 2]) << 8) |
                         static_cast<uint32_t>(data[pos + 3]);
            pos += 4;
        }

        while (pos <= data.size() && data.size() - pos >= 3) {
            uint16_t nameLength = (static_cast<uint16_t>(data[pos]) << 8) | data[pos + 1];
            if (nameLength == 0 && data[pos + 2] == 0x09) {
                pos += 3;
                return false;
            }
            pos += 2;
            if (data.size() - pos < static_cast<size_t>(nameLength) + 1) return false;
            std::string name(reinterpret_cast<const char*>(data.data() + pos), nameLength);
            pos += nameLength;
            uint8_t valueMarker = data[pos];
            if (name == propertyName && valueMarker == 0x02) {
                return readString(data, pos, value);
            }
            if (!skipValue(data, pos, valueMarker)) return false;
            if (marker == 0x08 && remaining > 0 && --remaining == 0) return false;
        }
        return false;
    }

    static bool skipValue(const std::vector<uint8_t>& data, size_t& pos, uint8_t marker) {
        size_t bytes = 0;
        switch (marker) {
            case 0x00: bytes = 9; break; // Number
            case 0x01: bytes = 2; break; // Boolean
            case 0x02: {
                if (data.size() - pos < 3) return false;
                size_t length = (static_cast<size_t>(data[pos + 1]) << 8) | data[pos + 2];
                bytes = 3 + length;
                break;
            }
            case 0x05: case 0x06: bytes = 1; break; // Null / Undefined
            case 0x0B: bytes = 11; break; // Date
            default: return false;
        }
        if (data.size() - pos < bytes) return false;
        pos += bytes;
        return true;
    }


    // ------------------------------------
};
