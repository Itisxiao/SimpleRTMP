#pragma once

#include <string>

class RtmpCommand {
public:
    static Amf0::Buffer createConnectCommand();
    static Amf0::Buffer createCreateStreamCommand();
    static Amf0::Buffer createPublishCommand(const std::string& streamName);
};
