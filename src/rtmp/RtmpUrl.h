#pragma once
#include <string>

struct RtmpUrl {
    std::string host;
    int port = 1935;
    std::string app;
    std::string stream;
};

bool parseRtmpUrl(const std::string& text, RtmpUrl& result);
