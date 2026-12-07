
#include "TcpClient.h"

#include <iostream>
#include <cstring>
#include <cerrno>

#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

TcpClient::TcpClient()
    : sockfd_(-1), connected_(false) {
}

TcpClient::~TcpClient() {
    close();
}

bool TcpClient::connectTo(const std::string& host, int port) {

    // 1. 创建 TCP Socket
    sockfd_ = socket(AF_INET, SOCK_STREAM, 0);

    if (sockfd_ < 0) {
        perror("socket");
        return false;
    }

    // 2. 解析服务器地址
    struct addrinfo hints {};
    struct addrinfo* result = nullptr;

    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    const std::string portStr = std::to_string(port);

    int status = getaddrinfo(
        host.c_str(),
        portStr.c_str(),
        &hints,
        &result
    );

    if (status != 0) {
        std::cerr << "getaddrinfo: "
                  << gai_strerror(status) << std::endl;
        close();
        return false;
    }

    // 3. 建立 TCP 连接
    status = ::connect(
        sockfd_,
        result->ai_addr,
        result->ai_addrlen
    );

    freeaddrinfo(result);

    if (status < 0) {
        perror("connect");
        close();
        return false;
    }

    connected_ = true;

    std::cout << "TCP connected successfully!"
              << std::endl;

    return true;
}

bool TcpClient::sendData(const char* data, size_t size) {

    if (!connected_) {
        return false;
    }

    size_t totalSent = 0;

    while (totalSent < size) {

        ssize_t sent = send(
            sockfd_,
            data + totalSent,
            size - totalSent,
            0
        );

        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }

            perror("send");
            return false;
        }

        if (sent == 0) {
            std::cerr << "Connection closed while sending"
                      << std::endl;
            return false;
        }

        totalSent += static_cast<size_t>(sent);
    }

    std::cout << "Sent " << totalSent
              << " bytes" << std::endl;

    return true;
}

void TcpClient::close() {

    if (sockfd_ >= 0) {
        ::close(sockfd_);
        sockfd_ = -1;
    }

    connected_ = false;
}

bool TcpClient::isConnected() const {
    return connected_;
}

bool TcpClient::recvData(char* buffer, size_t size) {

    if (!connected_) {
        return false;
    }

    size_t totalReceived = 0;

    while (totalReceived < size) {

        ssize_t received = recv(
            sockfd_,
            buffer + totalReceived,
            size - totalReceived,
            0
        );

        if (received < 0) {

            if (errno == EINTR) {
                continue;
            }

            perror("recv");
            return false;
        }

        if (received == 0) {
            std::cerr << "Server disconnected" << std::endl;
            return false;
        }

        totalReceived += static_cast<size_t>(received);
    }

    return true;
}

bool TcpClient::recvSome(
    std::vector<uint8_t>& buffer,
    size_t maxSize
) {
    buffer.resize(maxSize);

    ssize_t received = recv(
        sockfd_,
        buffer.data(),
        buffer.size(),
        0
    );

    if (received <= 0) {
        buffer.clear();
        return false;
    }

    buffer.resize(static_cast<size_t>(received));

    return true;
}