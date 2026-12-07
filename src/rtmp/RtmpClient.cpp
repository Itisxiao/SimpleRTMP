
#include "RtmpClient.h"

#include "Amf0.h"
#include "RtmpMessage.h"
#include "RtmpCommand.h"

#include <iostream>

bool RtmpClient::connect(
    const std::string& host,
    int port
) {
    // 1. 建立 TCP 连接
    if (!tcpClient_.connectTo(host, port)) {
        return false;
    }

    // 2. RTMP Handshake
    if (!handshake_.perform(tcpClient_)) {
        return false;
    }

    // 3. 发送 connect 命令
    if (!sendConnect()) {
        return false;
    }

    return true;
}

bool RtmpClient::sendConnect() {

    auto body = RtmpCommand::createConnectCommand();

    auto packet = RtmpMessageBuilder::makeCommand(body);

    if (packet.empty()) {
        return false;
    }

    if (!tcpClient_.sendData(
        reinterpret_cast<const char*>(packet.data()),
        packet.size()
    )) {
        return false;
    }

    std::cout << "RTMP connect sent" << std::endl;

    return true;
}


bool RtmpClient::waitConnectResult() {

    while (true) {

        // 1. 尝试从 Decoder 获取一条完整 RTMP Message
        RtmpMessage message;

        if (decoder_.popMessage(message)) {

            // 2. 只处理 AMF0 Command Message
            if (message.messageTypeId != 20) {
                continue;
            }

            size_t pos = 0;

            std::string commandName;
            double transactionId = 0;

            // 3. 读取 AMF0 Command Name
            if (!Amf0::readString(
    message.body,
    pos,
    commandName
)) {
                std::cerr << "Invalid AMF0 command name"
                          << std::endl;
                return false;
            }

            // 4. 读取 Transaction ID
            if (!Amf0::readNumber(
                message.body,
                pos,
                transactionId
            )) {
                std::cerr << "Invalid transaction ID"
                          << std::endl;
                return false;
            }

            std::cout << "Command: "
                      << commandName
                      << ", Transaction ID: "
                      << transactionId
                      << std::endl;

            // 5. 只关心 connect 请求的响应
            if (transactionId != 1.0) {
                continue;
            }

            // 6. 服务器明确返回错误
            if (commandName == "_error") {
                std::cerr << "Server returned _error"
                          << std::endl;
                return false;
            }

            // 7. 服务器返回成功结果
            if (commandName == "_result") {

                if (Amf0::containsText(
                    message.body,
                    "NetConnection.Connect.Success"
                )) {
                    std::cout << "RTMP connect success!"
                              << std::endl;
                    return true;
                }

                std::cerr << "RTMP connect was not accepted"
                          << std::endl;
                return false;
            }

            continue;
        }

        // 8. Decoder 还没有完整 Message，继续读取 TCP
        std::vector<uint8_t> received;

        if (!tcpClient_.recvSome(received)) {
            std::cerr << "TCP receive failed"
                      << std::endl;
            return false;
        }

        // 9. 将 TCP 字节交给 RTMP Chunk Decoder
        decoder_.feed(
            received.data(),
            received.size()
        );
    }

    return false;
}
