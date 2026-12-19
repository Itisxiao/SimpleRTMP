#pragma once

#include <string>

class RtmpCommand {
public:
    static Amf0::Buffer createConnectCommand(const std::string& app, const std::string& tcUrl);
    static Amf0::Buffer createCreateStreamCommand();
    static Amf0::Buffer createPublishCommand(const std::string& streamName);
};
