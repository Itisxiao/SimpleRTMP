
#include "Amf0.h"
#include "RtmpCommand.h"

Amf0::Buffer RtmpCommand::createConnectCommand() {

    Amf0::Buffer body;

    // 1. Command Name
    Amf0::writeString(body, "connect");

    // 2. Transaction ID
    Amf0::writeNumber(body, 1.0);

    // 3. Command Object
    body.push_back(0x03);

    Amf0::writePropertyName(body, "app");
    Amf0::writeString(body, "live");

    Amf0::writePropertyName(body, "flashVer");
    Amf0::writeString(body, "FMLE/3.0");

    Amf0::writePropertyName(body, "tcUrl");
    Amf0::writeString(body, "rtmp://127.0.0.1/live");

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
