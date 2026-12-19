
#include "RtmpClient.h"

#include "Amf0.h"
#include "RtmpMessage.h"
#include "RtmpCommand.h"
#include "../media/H264Reader.h"
#include "../media/AvcPacketizer.h"
#include "../media/FlvVideo.h"
#include "../media/FlvReader.h"

#include <iostream>
#include <iomanip>
#include <chrono>
#include <thread>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <functional>

namespace {
struct OutgoingMedia {
    std::vector<uint8_t> packet;
    uint32_t timestamp = 0;
    bool pace = false;
};

// The producer prepares RTMP packets while the calling thread remains the sole
// owner of socket writes. File inputs block on a full queue, so no tags are lost.
bool runMediaPipeline(const std::function<bool(const std::function<bool(OutgoingMedia)>&,
                                               const std::function<bool()>&)>& produce,
                     TcpClient& tcpClient)
{
    constexpr size_t Capacity = 32;
    std::mutex mutex;
    std::condition_variable readable, writable;
    std::deque<OutgoingMedia> queue;
    bool finished = false;
    bool producerOk = true;
    bool consumerFailed = false;

    auto enqueue = [&](OutgoingMedia item) {
        std::unique_lock<std::mutex> lock(mutex);
        writable.wait(lock, [&] { return queue.size() < Capacity || consumerFailed; });
        if (consumerFailed) return false;
        queue.push_back(std::move(item));
        readable.notify_one();
        return true;
    };
    auto shouldContinue = [&] {
        std::lock_guard<std::mutex> lock(mutex);
        return !consumerFailed;
    };

    std::thread producer([&] {
        const bool ok = produce(enqueue, shouldContinue);
        {
            std::lock_guard<std::mutex> lock(mutex);
            producerOk = ok;
            finished = true;
        }
        readable.notify_one();
    });

    using Clock = std::chrono::steady_clock;
    bool havePacedStart = false;
    uint32_t firstTimestamp = 0;
    Clock::time_point wallStart;
    bool sendOk = true;
    while (true) {
        OutgoingMedia item;
        {
            std::unique_lock<std::mutex> lock(mutex);
            readable.wait(lock, [&] { return !queue.empty() || finished; });
            if (queue.empty() && finished) break;
            item = std::move(queue.front());
            queue.pop_front();
            writable.notify_one();
        }
        if (item.pace) {
            if (!havePacedStart) {
                havePacedStart = true;
                firstTimestamp = item.timestamp;
                wallStart = Clock::now();
            }
            std::this_thread::sleep_until(wallStart +
                std::chrono::milliseconds(item.timestamp - firstTimestamp));
        }
        if (item.packet.empty() || !tcpClient.sendData(
                reinterpret_cast<const char*>(item.packet.data()), item.packet.size())) {
            sendOk = false;
            {
                std::lock_guard<std::mutex> lock(mutex);
                consumerFailed = true;
            }
            writable.notify_all();
            break;
        }
    }
    if (!sendOk) {
        std::lock_guard<std::mutex> lock(mutex);
        consumerFailed = true;
    }
    writable.notify_all();
    producer.join();
    return sendOk && producerOk;
}
}

bool RtmpClient::connect(
    const std::string &host,
    int port,
    const std::string &streamName,
    const std::string &app)
{
    app_ = app;
    tcUrl_ = "rtmp://" + host + ":" + std::to_string(port) + "/" + app;
    // 1. 建立 TCP 连接
    if (!tcpClient_.connectTo(host, port))
    {
        return false;
    }

    // sendConnect() completes the RTMP handshake and validates the response.
    if (!sendConnect())
    {
        return false;
    }

    return createStreamAndPublish(streamName);
}

bool RtmpClient::createStreamAndPublish(const std::string &streamName)
{
    auto body = RtmpCommand::createCreateStreamCommand();
    auto packet = RtmpMessageBuilder::makeCommand(body);
    if (packet.empty() || !tcpClient_.sendData(
                              reinterpret_cast<const char *>(packet.data()), packet.size()))
    {
        return false;
    }
    std::cout << "createStream sent" << std::endl;

    if (!waitCreateStreamResult(streamId_))
        return false;
    std::cout << "Created RTMP stream ID: " << streamId_ << std::endl;

    body = RtmpCommand::createPublishCommand(streamName);
    packet = RtmpMessageBuilder::makeCommand(body, streamId_);
    if (packet.empty() || !tcpClient_.sendData(
                              reinterpret_cast<const char *>(packet.data()), packet.size()))
    {
        return false;
    }
    std::cout << "Publish command sent for stream: " << streamName << std::endl;
    return waitPublishStart();
}

bool RtmpClient::publishH264File(const std::string &path, uint32_t fpsNum, uint32_t fpsDen)
{
    return runMediaPipeline([&](const auto& enqueue, const auto& keepRunning) {
        H264Reader reader;
        if (!reader.open(path)) {
            std::cerr << "Failed to open H264 file: " << path << std::endl;
            return false;
        }
        AvcPacketizer packetizer;
        std::vector<uint8_t> nalu, sps, pps;
        while ((sps.empty() || pps.empty()) && reader.readNext(nalu)) {
            const uint8_t type = nalu[0] & 0x1f;
            if (type == 7) sps = nalu;
            else if (type == 8) pps = nalu;
        }
        if (reader.hasError()) return false;
        reader.rewind();
        if (!packetizer.setConfiguration(sps, pps)) {
            std::cerr << "H264 stream is missing valid SPS/PPS" << std::endl;
            return false;
        }
        const auto& info = packetizer.info();
        std::cout << "H264: " << info.width << "x" << info.height << ", profile "
                  << unsigned(info.profile) << ", level " << unsigned(info.level) << std::endl;
        auto makeItem = [&](const std::vector<uint8_t>& payload, uint32_t timestamp) {
            auto body = FlvVideo::makeMessage(payload);
            return OutgoingMedia{RtmpMessageBuilder::makeVideo(body, streamId_, timestamp),
                                 timestamp, true};
        };
        if (!enqueue(makeItem(packetizer.sequenceHeader(), 0))) return false;
        uint32_t rateNum = fpsNum ? fpsNum : (info.fpsNum ? info.fpsNum : 25);
        uint32_t rateDen = fpsNum ? fpsDen : (info.fpsNum ? info.fpsDen : 1);
        if (!rateDen) return false;
        std::cout << "Frame rate: " << rateNum << "/" << rateDen << std::endl;
        uint64_t frameIndex = 0;
        while (keepRunning()) {
            bool sentFrame = false;
            bool keyFrame = false;
            std::vector<std::vector<uint8_t>> frame;
            auto flush = [&]() {
                if (frame.empty()) return true;
                uint64_t ms = (frameIndex * 1000ULL * rateDen) / rateNum;
                if (ms > UINT32_MAX) return false;
                if (!enqueue(makeItem(packetizer.framePacket(frame, keyFrame), static_cast<uint32_t>(ms))))
                    return false;
                ++frameIndex;
                sentFrame = true;
                frame.clear();
                keyFrame = false;
                return true;
            };
            while (reader.readNext(nalu)) {
                if (!keepRunning()) return false;
                uint8_t type = nalu[0] & 0x1f;
                // AUD and parameter sets delimit access units.
                if (type == 9 || type == 7 || type == 8) {
                    if (!flush()) return false;
                    continue;
                }
                if (type < 1 || type > 5) continue;
                // first_mb_in_slice is the first unsigned Exp-Golomb field.
                // Its code is '1' when the slice starts at macroblock zero.
                if (nalu.size() < 2) return false;
                if ((nalu[1] & 0x80) && !flush()) return false;
                keyFrame = keyFrame || type == 5;
                frame.push_back(nalu);
            }
            if (reader.hasError() || !flush()) return false;
            if (!sentFrame) {
                std::cerr << "H264 file contains no video frames" << std::endl;
                return false;
            }
            reader.rewind();
        }
        return true;
    }, tcpClient_);
}

bool RtmpClient::publishFlvFile(const std::string &path)
{
    return runMediaPipeline([&](const auto& enqueue, const auto&) {
      FlvReader reader;
      if (!reader.open(path)) {
          std::cerr << "Failed to open FLV: " << reader.error() << std::endl;
          return false;
      }
      bool haveFirstAv = false;
      uint64_t index = 0;
      FlvTag tag;
      while (reader.readNext(tag)) {
        if (tag.type != 9 && tag.type != 8) { ++index; continue; }
        if (tag.type == 9 && (tag.payload.size() < 5 || (tag.payload[0] & 0x0f) != 7)) {
            std::cerr << "Unsupported or malformed video tag at " << index << std::endl;
            return false;
        }
        if (tag.type == 9 && tag.payload[1] != 0 && tag.payload[1] != 1) {
            std::cerr << "Unsupported AVC packet type " << unsigned(tag.payload[1]) << std::endl;
            return false;
        }
        if (tag.type == 8 && tag.payload.empty()) { ++index; continue; }
        haveFirstAv = true;

        // FLV VideoTag payload is already the RTMP video message body; preserve its
        // AVC header and NALU length prefixes, stripping only the FLV Tag envelope.
        auto packet = tag.type == 9
            ? RtmpMessageBuilder::makeVideo(tag.payload, streamId_, tag.timestamp)
            : RtmpMessageBuilder::makeAudio(tag.payload, streamId_, tag.timestamp);
        if (packet.empty() || !enqueue(OutgoingMedia{std::move(packet), tag.timestamp, true})) {
            std::cerr << "Failed queueing FLV " << (tag.type == 9 ? "video" : "audio")
                      << " tag " << index << std::endl;
            return false;
        }
        std::cout << "FLV tag=" << index << " -> RTMP "
                  << (tag.type == 9 ? "video" : "audio") << " message timestamp="
                  << tag.timestamp << "ms payload=" << tag.payload.size() << " bytes";
        if (tag.type == 9) std::cout << " AVC packet=" << unsigned(tag.payload[1]);
        std::cout << std::endl;
        ++index;
    }
      if (!reader.error().empty()) {
        std::cerr << "FLV parse failed: " << reader.error() << std::endl;
        return false;
    }
      if (!haveFirstAv) {
        std::cerr << "FLV contains no audio or AVC video tags" << std::endl;
        return false;
    }
      return true;
    }, tcpClient_);
}

bool RtmpClient::waitPublishStart()
{
    while (true)
    {
        RtmpMessage message;
        if (!decoder_.popMessage(message))
        {
            std::vector<uint8_t> received;
            if (!tcpClient_.recvSome(received))
                return false;
            decoder_.feed(received.data(), received.size());
            continue;
        }
        if (message.messageTypeId != 20)
            continue;

        size_t pos = 0;
        std::string commandName;
        double transactionId = 0;
        if (!Amf0::readString(message.body, pos, commandName) ||
            !Amf0::readNumber(message.body, pos, transactionId))
        {
            std::cerr << "Invalid publish status command" << std::endl;
            return false;
        }
        if (commandName != "onStatus")
            continue;

        if (pos < message.body.size() && message.body[pos] == 0x05)
            ++pos;
        std::string code;
        if (!Amf0::readObjectStringProperty(message.body, pos, "code", code))
        {
            std::cerr << "Could not read publish status code" << std::endl;
            return false;
        }
        std::cout << "Publish status: " << code << std::endl;
        if (code == "NetStream.Publish.Start")
        {
            std::cout << "RTMP publish started successfully" << std::endl;
            return true;
        }
        std::cerr << "RTMP publish failed with status: " << code << std::endl;
        return false;
    }
}

bool RtmpClient::waitCreateStreamResult(uint32_t &streamId)
{
    while (true)
    {
        RtmpMessage message;
        if (!decoder_.popMessage(message))
        {
            std::vector<uint8_t> received;
            if (!tcpClient_.recvSome(received))
                return false;
            decoder_.feed(received.data(), received.size());
            continue;
        }
        if (message.messageTypeId != 20)
            continue;

        size_t pos = 0;
        std::string name;
        double transactionId = 0;
        if (!Amf0::readString(message.body, pos, name) ||
            !Amf0::readNumber(message.body, pos, transactionId))
        {
            std::cerr << "Invalid createStream response" << std::endl;
            return false;
        }
        if (transactionId != 2.0)
            continue;
        if (name == "_error" || name != "_result")
        {
            std::cerr << "Server rejected createStream" << std::endl;
            return false;
        }
        double returnedStreamId = 0;
        if (pos >= message.body.size() || message.body[pos++] != 0x05 ||
            !Amf0::readNumber(message.body, pos, returnedStreamId) ||
            returnedStreamId <= 0 || returnedStreamId > 0xFFFFFFFF ||
            returnedStreamId != static_cast<uint32_t>(returnedStreamId))
        {
            std::cerr << "Invalid createStream stream ID" << std::endl;
            return false;
        }
        streamId = static_cast<uint32_t>(returnedStreamId);
        return true;
    }
}

bool RtmpClient::sendConnect()
{

    // Complete the RTMP C0/C1, S0/S1, C2, S2 handshake before sending commands.
    if (!handshake_.perform(tcpClient_))
    {
        return false;
    }

    auto body = RtmpCommand::createConnectCommand(app_, tcUrl_);

    auto packet = RtmpMessageBuilder::makeCommand(body);

    if (packet.empty())
    {
        return false;
    }

    if (!tcpClient_.sendData(
            reinterpret_cast<const char *>(packet.data()),
            packet.size()))
    {
        return false;
    }

    std::cout << "RTMP connect sent" << std::endl;

    // Sending the command alone is not a completed RTMP connection.
    return waitConnectResult();
}

bool RtmpClient::waitConnectResult()
{

    while (true)
    {

        // 1. 尝试从 Decoder 获取一条完整 RTMP Message
        RtmpMessage message;

        if (decoder_.popMessage(message))
        {

            // 2. 只处理 AMF0 Command Message
            if (message.messageTypeId != 20)
            {
                continue;
            }

            size_t pos = 0;

            std::string commandName;
            double transactionId = 0;

            // 3. 读取 AMF0 Command Name
            if (!Amf0::readString(
                    message.body,
                    pos,
                    commandName))
            {
                std::cerr << "Invalid AMF0 command name"
                          << std::endl;
                return false;
            }

            // 4. 读取 Transaction ID
            if (!Amf0::readNumber(
                    message.body,
                    pos,
                    transactionId))
            {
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
            if (transactionId != 1.0)
            {
                continue;
            }

            // 6. 服务器明确返回错误
            if (commandName == "_error")
            {
                std::cerr << "Server returned _error"
                          << std::endl;
                return false;
            }

            // 7. 服务器返回成功结果
            if (commandName == "_result")
            {
                std::string code;
                bool foundCode = false;
                // Servers commonly return either null + info object, or one
                // or more info objects directly (SRS includes an extra object).
                size_t resultPos = pos;
                while (resultPos < message.body.size()) {
                    const auto marker = message.body[resultPos];
                    if (marker == 0x05 || marker == 0x06) {
                        ++resultPos;
                        continue;
                    }
                    if (marker != 0x03 && marker != 0x08) break;
                    size_t next = resultPos;
                    if (Amf0::readObjectStringProperty(message.body, next, "code", code)) {
                        foundCode = true;
                        break;
                    }
                    // The reader advances past the object terminator on a miss.
                    // Continue at the next top-level value.
                    if (next <= resultPos) break;
                    resultPos = next;
                }
                if (foundCode)
                {
                    std::cout << "Connect result code: " << code << std::endl;
                    if (code == "NetConnection.Connect.Success")
                    {
                        std::cout << "RTMP connect success!" << std::endl;
                        return true;
                    }
                    std::cerr << "Server rejected RTMP connect (code: "
                              << code << ")" << std::endl;
                }
                else
                {
                    std::cerr << "Could not parse connect result object. AMF0 body: ";
                    for (uint8_t byte : message.body)
                    {
                        std::cerr << std::hex << std::setw(2) << std::setfill('0')
                                  << static_cast<unsigned>(byte) << ' ';
                    }
                    std::cerr << std::dec << std::endl;
                }

                return false;
            }

            continue;
        }

        // 8. Decoder 还没有完整 Message，继续读取 TCP
        std::vector<uint8_t> received;

        if (!tcpClient_.recvSome(received))
        {
            std::cerr << "TCP receive failed"
                      << std::endl;
            return false;
        }

        // 9. 将 TCP 字节交给 RTMP Chunk Decoder
        decoder_.feed(
            received.data(),
            received.size());
    }

    return false;
}
