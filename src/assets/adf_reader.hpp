#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace pd {

struct AdfFileEntry {
    std::string originalPath;
    std::vector<uint8_t> data;
};

class AdfReader {
public:
    bool loadFromFile(const std::string& path);
    bool loadFromMemory(const std::vector<uint8_t>& image);

    const std::string& volumeName() const { return volumeName_; }
    bool isFFS() const { return isFFS_; }
    const std::unordered_map<std::string, AdfFileEntry>& files() const { return files_; }

    const std::vector<uint8_t>* findFile(const std::string& relPath) const;

private:
    void walkDirectory(const std::vector<uint8_t>& img, uint32_t blockNum, const std::string& prefix);

    std::string volumeName_;
    bool isFFS_ = false;
    std::unordered_map<std::string, AdfFileEntry> files_; // lowercase key
};

} // namespace pd
