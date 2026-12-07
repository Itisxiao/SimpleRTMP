
#pragma once

#include <string>
#include <vector>
#include <cstdint>

class TcpClient {
public:
    TcpClient();
    ~TcpClient();

    bool connectTo(const std::string& host, int port);

    bool sendData(const char* data, size_t size);

    void close();

    bool isConnected() const;

    bool recvData(char* buffer, size_t size);

    bool recvSome(
        std::vector<uint8_t>& buffer,
        size_t maxSize = 4096
    );

private:
    int sockfd_;
    bool connected_;
};
