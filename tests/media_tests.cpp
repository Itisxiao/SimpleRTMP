#include "rtmp/RtmpUrl.h"
#include "rtmp/Amf0.h"
#include "media/H264Reader.h"
#include "media/AvcPacketizer.h"
#include "media/FlvReader.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

static void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

int main() {
    auto dir = std::filesystem::temp_directory_path() /
        ("simplertmp-tests-" + std::to_string(std::filesystem::hash_value(std::filesystem::current_path())));
    std::filesystem::create_directories(dir);
    try {
        // Two consecutive objects in a connect result, as returned by RTMP servers.
        Amf0::Buffer response;
        response.push_back(0x03);
        Amf0::writePropertyName(response, "fmsVer");
        Amf0::writeString(response, "FMS/3,0,1,123");
        Amf0::writePropertyName(response, "capabilities");
        Amf0::writeNumber(response, 31);
        Amf0::writeObjectEnd(response);
        response.push_back(0x03);
        Amf0::writePropertyName(response, "level");
        Amf0::writeString(response, "status");
        Amf0::writePropertyName(response, "code");
        Amf0::writeString(response, "NetConnection.Connect.Success");
        Amf0::writeObjectEnd(response);
        size_t cursor = 0;
        std::string code;
        check(!Amf0::readObjectStringProperty(response, cursor, "code", code), "first object has no code");
        check(Amf0::readObjectStringProperty(response, cursor, "code", code) &&
              code == "NetConnection.Connect.Success", "second object code");
        RtmpUrl url;
        check(parseRtmpUrl("rtmp://test.example/live/test", url) &&
              url.host == "test.example" && url.port == 1935 &&
              url.app == "live" && url.stream == "test", "default URL");
        check(parseRtmpUrl("rtmp://localhost:1940/live/channel/sub", url) &&
              url.port == 1940 && url.stream == "channel/sub", "custom URL");
        check(parseRtmpUrl("rtmp://tx.direct.huya.com/huyalive/1199536928189?seq=1797663601720&type=simple", url) &&
              url.host == "tx.direct.huya.com" && url.app == "huyalive" &&
              url.stream == "1199536928189?seq=1797663601720&type=simple", "query URL");
        check(parseRtmpUrl(std::string("rtmp") + char(92) + "://host/live/test?x", url) &&
              url.stream == "test?x", "escaped scheme");
        for (const auto* invalid : {"http://host/live/test", "rtmp://host", "rtmp://host/live",
             "rtmp://host:0/live/test", "rtmp://host:65536/live/test",
             "rtmp://host/live/", "rtmp://host/live/a b"})
            check(!parseRtmpUrl(invalid, url), "invalid URL");
        auto path = dir / "sample.h264";
        const unsigned char bytes[] = {0,0,0,1,0x67,0x12,0,0,1,0x68,0x34,0,0,0,1,0x65,0x80,0,0};
        { std::ofstream f(path, std::ios::binary); f.write(reinterpret_cast<const char*>(bytes), sizeof bytes); }
        H264Reader reader;
        check(reader.open(path.string()), "open");
        std::vector<uint8_t> n;
        check(reader.readNext(n) && n == std::vector<uint8_t>({0x67,0x12}), "four-byte prefix");
        check(reader.readNext(n) && n == std::vector<uint8_t>({0x68,0x34}), "three-byte prefix");
        check(reader.readNext(n) && n == std::vector<uint8_t>({0x65,0x80}), "last nalu");
        check(!reader.readNext(n) && !reader.hasError(), "eof");
        reader.rewind();
        check(reader.readNext(n) && n[0] == 0x67, "rewind");
        check(!reader.open((dir / "missing").string()), "missing file");
        H264SpsInfo info;
        check(!H264Parser::parseSps({0x67}, info), "invalid sps");
        AvcPacketizer packetizer;
        check(!packetizer.setConfiguration({0x67}, {0x68}), "invalid config");
        auto packet = packetizer.framePacket({{0x65,0x80},{0x65,0x40}}, true);
        check(packet.size() == 17 && packet[0] == 0x17 && packet[8] == 2 && packet[14] == 2, "multi-slice packet");
        H264Reader real;
        check(real.open(SAMPLE_H264), "bundled sample open");
        bool foundSps = false;
        while (real.readNext(n)) {
            if ((n[0] & 31) == 7) {
                check(H264Parser::parseSps(n, info) && info.width && info.height, "bundled SPS");
                foundSps = true;
                break;
            }
        }
        check(foundSps, "bundled SPS missing");
        auto flv = dir / "bad.flv";
        { std::ofstream f(flv, std::ios::binary); f << "bad"; }
        FlvReader fr;
        check(!fr.open(flv.string()) && !fr.error().empty(), "invalid flv");
        std::filesystem::remove_all(dir);
        std::cout << "Media tests passed\n";
    } catch (const std::exception& e) {
        std::filesystem::remove_all(dir);
        std::cerr << e.what() << '\n';
        return 1;
    }
}
