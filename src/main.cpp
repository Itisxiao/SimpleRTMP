
#include "net/TcpClient.h"
#include "rtmp/RtmpHandshake.h"

#include <iostream>

int main() {

    TcpClient client;

    // 连接本机 SRS
    if (!client.connectTo("127.0.0.1", 1935)) {
        std::cerr << "Failed to connect SRS" << std::endl;
        return 1;
    }

    std::cout << "Connected to SRS!" << std::endl;
    std::cout << "Press Enter to disconnect..." << std::endl;

    RtmpHandshake handshake;

    if (!handshake.perform(client)) {
        std::cerr << "Handshake failed!" << std::endl;
        return 1;
    }

    std::cout << "Ready for RTMP commands!" << std::endl;

    return 0;
}
