
#include "rtmp/RtmpClient.h"

#include <iostream>

int main(int argc, char** argv) {

    RtmpClient client;

    if (!client.connect("127.0.0.1", 1935,"test")) {
        std::cerr << "RTMP connection failed" << std::endl;
        return 1;
    }

    const bool flvMode = argc == 3 && std::string(argv[1]) == "--flv";
    const std::string path = flvMode ? argv[2] : "src/media/test.h264";
    if (argc != 1 && !flvMode) {
        std::cerr << "Usage: SimpleRTMP [--flv file.flv]" << std::endl;
        return 2;
    }
    if (!(flvMode ? client.publishFlvFile(path) : client.publishH264File(path))) {
        std::cerr << (flvMode ? "FLV publish failed" : "H264 publish failed") << std::endl;
        return 1;
    }
    std::cout << "RTMP H264 publish completed" << std::endl;

    return 0;
}
