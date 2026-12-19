
#include "Amf0.h"
#include "RtmpCommand.h"

Amf0::Buffer RtmpCommand::createConnectCommand(const std::string& app, const std::string& tcUrl) {

    Amf0::Buffer body;

    // 1. Command Name
    Amf0::writeString(body, "connect");

    // 2. Transaction ID
    Amf0::writeNumber(body, 1.0);

    // 3. Command Object
    body.push_back(0x03);

    Amf0::writePropertyName(body, "app");
    Amf0::writeString(body, app);

    Amf0::writePropertyName(body, "flashVer");
    Amf0::writeString(body, "FMLE/3.0");

    Amf0::writePropertyName(body, "tcUrl");
    Amf0::writeString(body, tcUrl);

    Amf0::writePropertyName(body, "fpad");
    Amf0::writeBoolean(body, false);

    Amf0::writePropertyName(body, "capabilities");
    Amf0::writeNumber(body, 15.0);

    Amf0::writePropertyName(body, "audioCodecs");
    Amf0::writeNumber(body, 4071.0);

    Amf0::writePropertyName(body, "videoCodecs");
    Amf0::writeNumber(body, 252.0);

    Amf0::writePropertyName(body, "videoFunction");
    Amf0::writeNumber(body, 1.0);

    Amf0::writePropertyName(body, "objectEncoding");
    Amf0::writeNumber(body, 0.0);

    // Object End
    Amf0::writeObjectEnd(body);

    return body;
}

Amf0::Buffer RtmpCommand::createCreateStreamCommand() {
    Amf0::Buffer body;
    Amf0::writeString(body, "createStream");
    Amf0::writeNumber(body, 2.0);
    body.push_back(0x05); // null command object
    return body;
}

Amf0::Buffer RtmpCommand::createPublishCommand(const std::string& streamName) {
    Amf0::Buffer body;
    Amf0::writeString(body, "publish");
    Amf0::writeNumber(body, 0.0); // publish has no transaction response
    body.push_back(0x05); // null command object
    Amf0::writeString(body, streamName);
    Amf0::writeString(body, "live");
    return body;
}
