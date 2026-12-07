
#include "rtmp/RtmpClient.h"

#include <iostream>

int main() {

    RtmpClient client;

    if (!client.connect("127.0.0.1", 1935,"test")) {
        std::cerr << "RTMP connection failed" << std::endl;
        return 1;
    }

    std::cout << "RTMP connect command sent!" << std::endl;

    return 0;
}
