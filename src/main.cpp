#include "rtmp/RtmpClient.h"
#include "rtmp/RtmpUrl.h"

#include <charconv>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    std::string host = "127.0.0.1", app = "live", stream = "test";
    std::string path = "src/media/test.h264";
    int port = 1935;
    uint32_t fpsNum = 0, fpsDen = 1;
    bool flv = false;
    bool urlSet = false, connectionSet = false;
    RtmpUrl url;
    auto usage = [] {
        std::cout << "Usage: SimpleRTMP [--h264 FILE | --flv FILE] [--host HOST] "
                     "[--port PORT] [--app APP] [--stream NAME] [--fps NUM[/DEN]]\n"
                     "       SimpleRTMP --url rtmp://HOST[:PORT]/APP/STREAM [--h264 FILE | --flv FILE]\n";
    };
    bool inputSet = false;
    for (int i = 1; i < argc; ++i) {
        std::string option = argv[i];
        if (option == "--help") { usage(); return 0; }
        if (option.rfind("rtmp", 0) == 0) {
            if (urlSet || !parseRtmpUrl(option, url)) { usage(); return 2; }
            urlSet = true;
            continue;
        }
        if (i + 1 >= argc) { usage(); return 2; }
        std::string value = argv[++i];
        if (value.empty()) { usage(); return 2; }
        if (option == "--url") {
            if (urlSet || !parseRtmpUrl(value, url)) {
                std::cerr << "Invalid RTMP URL\n"; return 2;
            }
            urlSet = true;
        } else if (option == "--h264" || option == "--flv") {
            if (inputSet) { usage(); return 2; }
            inputSet = true;
            flv = option == "--flv";
            path = value;
        } else if (option == "--host") { host = value; connectionSet = true; }
        else if (option == "--app") { app = value; connectionSet = true; }
        else if (option == "--stream") { stream = value; connectionSet = true; }
        else if (option == "--fps") {
            auto slash = value.find('/');
            auto parseRate = [](const std::string& part, uint32_t& number) {
                auto r = std::from_chars(part.data(), part.data() + part.size(), number);
                return r.ec == std::errc{} && r.ptr == part.data() + part.size() &&
                       number > 0 && number <= 1000000;
            };
            if (!parseRate(value.substr(0, slash), fpsNum) ||
                (slash != std::string::npos && !parseRate(value.substr(slash + 1), fpsDen))) {
                usage(); return 2;
            }
        }
        else if (option == "--port") {
            connectionSet = true;
            auto result = std::from_chars(value.data(), value.data() + value.size(), port);
            if (result.ec != std::errc{} || result.ptr != value.data() + value.size() ||
                port < 1 || port > 65535) { usage(); return 2; }
        } else { usage(); return 2; }
    }
    if (urlSet && connectionSet) {
        std::cerr << "Use either an RTMP URL or separate connection options\n"; return 2;
    }
    if (urlSet) {
        host = url.host; port = url.port; app = url.app; stream = url.stream;
    }
    if (flv && fpsNum) { usage(); return 2; }
    RtmpClient client;
    if (!client.connect(host, port, stream, app)) {
        std::cerr << "RTMP connection failed\n";
        return 1;
    }
    if (!(flv ? client.publishFlvFile(path) : client.publishH264File(path, fpsNum, fpsDen))) {
        std::cerr << "Media publish failed\n";
        return 1;
    }
    std::cout << "RTMP publish completed\n";
    return 0;
}
