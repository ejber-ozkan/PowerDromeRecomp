#include "assets/adf_reader.hpp"
#include "math3d.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>

namespace pd {

namespace {
constexpr size_t kBlockSize = 512;
constexpr size_t kAdfMinSize = 901120; // Standard DD 880KB Amiga floppy

std::string toLowerNorm(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '\\') out.push_back('/');
        else out.push_back(char(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}
} // namespace

bool AdfReader::loadFromFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return false;
    auto sz = f.tellg();
    if (sz < static_cast<std::streamoff>(kAdfMinSize)) return false;
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(buf.data()), sz);
    return loadFromMemory(buf);
}

bool AdfReader::loadFromMemory(const std::vector<uint8_t>& img) {
    files_.clear();
    if (img.size() < kAdfMinSize) return false;
    if (img[0] != 'D' || img[1] != 'O' || img[2] != 'S') return false;

    isFFS_ = (img[3] & 1) != 0;
    uint32_t rootBlock = 880;
    const uint8_t* rb = img.data() + rootBlock * kBlockSize;
    uint32_t nameLen = std::min<uint32_t>(rb[432], 30);
    volumeName_.assign(reinterpret_cast<const char*>(rb + 433), nameLen);

    walkDirectory(img, rootBlock, "");
    return !files_.empty();
}

void AdfReader::walkDirectory(const std::vector<uint8_t>& img, uint32_t blockNum, const std::string& prefix) {
    const uint32_t maxBlocks = static_cast<uint32_t>(img.size() / kBlockSize);
    if (blockNum >= maxBlocks) return;

    const uint8_t* b = img.data() + blockNum * kBlockSize;
    uint32_t htSize = readBE32(b + 12);
    if (htSize == 0 || htSize > 72) htSize = 72;

    for (uint32_t i = 0; i < htSize; ++i) {
        uint32_t entry = readBE32(b + 24 + i * 4);
        int guard = 0;
        while (entry != 0 && entry < maxBlocks && ++guard < 2048) {
            const uint8_t* eb = img.data() + entry * kBlockSize;
            int32_t secType = readBE32s(eb + 508);
            uint32_t nlen = std::min<uint32_t>(eb[432], 30);
            std::string name(reinterpret_cast<const char*>(eb + 433), nlen);
            std::string fullPath = prefix.empty() ? name : (prefix + "/" + name);
            uint32_t nextHash = readBE32(eb + 496);

            if (secType == 2) { // ST_USERDIR
                walkDirectory(img, entry, fullPath);
            } else if (secType == -3) { // ST_FILE
                uint32_t fileSize = readBE32(eb + 324);
                std::vector<uint8_t> out;
                out.reserve(fileSize);
                uint32_t rem = fileSize;

                if (isFFS_) {
                    const uint8_t* hdr = eb;
                    int extGuard = 0;
                    while (hdr && rem > 0 && ++extGuard < 512) {
                        uint32_t highSeq = std::min<uint32_t>(readBE32(hdr + 8), 72);
                        for (uint32_t k = 0; k < highSeq && rem > 0; ++k) {
                            uint32_t db = readBE32(hdr + 308 - k * 4);
                            if (db >= maxBlocks) { rem = 0; break; }
                            uint32_t take = std::min<uint32_t>(kBlockSize, rem);
                            const uint8_t* dbb = img.data() + db * kBlockSize;
                            out.insert(out.end(), dbb, dbb + take);
                            rem -= take;
                        }
                        uint32_t ext = readBE32(hdr + 504);
                        hdr = (ext != 0 && ext < maxBlocks) ? (img.data() + ext * kBlockSize) : nullptr;
                    }
                } else {
                    uint32_t db = readBE32(eb + 16);
                    int blkGuard = 0;
                    while (db != 0 && db < maxBlocks && rem > 0 && ++blkGuard < 4096) {
                        const uint8_t* dbb = img.data() + db * kBlockSize;
                        uint32_t dsize = std::min<uint32_t>(readBE32(dbb + 12), 488);
                        uint32_t take = std::min<uint32_t>(dsize, rem);
                        out.insert(out.end(), dbb + 24, dbb + 24 + take);
                        rem -= take;
                        db = readBE32(dbb + 16);
                    }
                }
                files_[toLowerNorm(fullPath)] = AdfFileEntry{fullPath, std::move(out)};
            }
            entry = nextHash;
        }
    }
}

const std::vector<uint8_t>* AdfReader::findFile(const std::string& relPath) const {
    auto it = files_.find(toLowerNorm(relPath));
    return (it != files_.end()) ? &it->second.data : nullptr;
}

} // namespace pd
