
#include "net/TcpClient.h"

#include <iostream>
#include <string>

int main() {

    TcpClient client;

    // 连接本机 SRS
    if (!client.connectTo("127.0.0.1", 1935)) {
        std::cerr << "Failed to connect SRS" << std::endl;
        return 1;
    }

    std::cout << "Connected to SRS!" << std::endl;
    std::cout << "Press Enter to disconnect..." << std::endl;

    std::string input;
    std::getline(std::cin, input);

    client.close();

    std::cout << "Disconnected." << std::endl;

    return 0;
}
