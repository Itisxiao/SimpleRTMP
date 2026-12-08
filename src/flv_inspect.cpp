#include "media/FlvReader.h"

#include <iostream>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: FlvInspect <file.flv>\n";
        return 2;
    }
    FlvReader reader;
    if (!reader.open(argv[1])) {
        std::cerr << "FLV open failed: " << reader.error() << '\n';
        return 1;
    }
    FlvTag tag;
    uint64_t index = 0;
    while (reader.readNext(tag)) {
        std::cout << "tag=" << index++ << " type=" << static_cast<unsigned>(tag.type)
                  << " dataSize=" << tag.dataSize << " timestamp=" << tag.timestamp
                  << "ms streamId=" << tag.streamId << '\n';
    }
    if (!reader.error().empty()) {
        std::cerr << "FLV parse failed: " << reader.error() << '\n';
        return 1;
    }
    return 0;
}
