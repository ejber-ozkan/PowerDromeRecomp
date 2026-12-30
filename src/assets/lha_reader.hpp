#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace pd {

struct LhaFileEntry {
    std::string originalPath;
    std::vector<uint8_t> data;
};

// Pure C++20 LHA archive reader supporting -lh0- (stored) and -lh4-/-lh5-/-lh6-/-lh7- (LZSS + canonical Huffman)
class LhaReader {
public:
    bool loadFromFile(const std::string& path);
    bool loadFromMemory(const std::vector<uint8_t>& archive);

    const std::unordered_map<std::string, LhaFileEntry>& files() const { return files_; }

private:
    std::unordered_map<std::string, LhaFileEntry> files_;
};

} // namespace pd
