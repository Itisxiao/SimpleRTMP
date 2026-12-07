
#include "rtmp/RtmpClient.h"

#include <iostream>

int main() {

    RtmpClient client;

    if (!client.connect("127.0.0.1", 1935,"test")) {
        std::cerr << "RTMP connection failed" << std::endl;
        return 1;
    }

    if (!client.publishH264File("src/media/test.h264")) {
        std::cerr << "H264 publish failed" << std::endl;
        return 1;
    }
    std::cout << "RTMP H264 publish completed" << std::endl;

    return 0;
}
