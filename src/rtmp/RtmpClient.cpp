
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

    // sendConnect() completes the RTMP handshake and validates the response.
    if (!sendConnect()) {
        return false;
    }

    return true;
}

bool RtmpClient::sendConnect() {

    // Complete the RTMP C0/C1, S0/S1, C2, S2 handshake before sending commands.
    if (!handshake_.perform(tcpClient_)) {
        return false;
    }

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

    // Sending the command alone is not a completed RTMP connection.
    return waitConnectResult();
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
                // _result arguments: server info (typically null), then info object.
                if (pos < message.body.size() && message.body[pos++] == 0x05) {
                    std::string code;
                    if (Amf0::readObjectStringProperty(
                        message.body, pos, "code", code
                    ) && code == "NetConnection.Connect.Success") {
                    std::cout << "RTMP connect success!"
                              << std::endl;
                    return true;
                    }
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
