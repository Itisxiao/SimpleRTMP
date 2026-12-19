#include "RtmpUrl.h"
#include <charconv>
#include <cctype>
#include <utility>

bool parseRtmpUrl(const std::string& input, RtmpUrl& result)
{
    std::string text = input;
    // Accept a literal backslash before the scheme colon in quoted arguments.
    if (text.size() >= 8 && text.compare(0, 4, "rtmp") == 0 &&
        text[4] == char(92) && text[5] == ':') text.erase(4, 1);
    constexpr const char* scheme = "rtmp://";
    if (text.compare(0, 7, scheme) != 0 || text.find('#') != std::string::npos)
        return false;
    for (unsigned char ch : text)
        if (std::isspace(ch) || std::iscntrl(ch)) return false;
    auto query = text.find('?');
    auto slash = text.find('/', 7);
    if (slash == std::string::npos || (query != std::string::npos && query < slash)) return false;
    auto authority = text.substr(7, slash - 7);
    if (authority.empty() || authority.find_first_of("@[]") != std::string::npos) return false;
    RtmpUrl parsed;
    auto colon = authority.find(':');
    parsed.host = authority.substr(0, colon);
    if (parsed.host.empty()) return false;
    if (colon != std::string::npos) {
        auto port = authority.substr(colon + 1);
        auto r = std::from_chars(port.data(), port.data() + port.size(), parsed.port);
        if (r.ec != std::errc{} || r.ptr != port.data() + port.size() ||
            parsed.port < 1 || parsed.port > 65535) return false;
    }
    auto split = text.find('/', slash + 1);
    if (split == std::string::npos || (query != std::string::npos && query < split)) return false;
    parsed.app = text.substr(slash + 1, split - slash - 1);
    parsed.stream = text.substr(split + 1);
    auto streamPath = parsed.stream.substr(0, parsed.stream.find('?'));
    if (parsed.app.empty() || streamPath.empty() || streamPath.back() == '/') return false;
    result = std::move(parsed);
    return true;
}
