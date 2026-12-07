
#pragma once

#include <string>

class TcpClient {
public:
    TcpClient();
    ~TcpClient();

    bool connectTo(const std::string& host, int port);

    bool sendData(const char* data, size_t size);

    void close();

    bool isConnected() const;

    bool recvData(char* buffer, size_t size);

private:
    int sockfd_;
    bool connected_;
};
