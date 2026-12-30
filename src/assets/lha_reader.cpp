#include "assets/lha_reader.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <fstream>

namespace pd {

namespace {

uint16_t readLE16(const uint8_t* p) {
    return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
}
uint32_t readLE32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

std::string normLower(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        char ch = (c == '\\' || static_cast<unsigned char>(c) == 0xFF)
                      ? '/'
                      : char(std::tolower(static_cast<unsigned char>(c)));
        if (ch == '/' && (out.empty() || out.back() == '/')) continue;
        out.push_back(ch);
    }
    return out;
}

// Standard LHA LH4/5/6/7 canonical Huffman + sliding window LZSS decoder
class LhDecoder {
public:
    bool decode(const uint8_t* src, size_t srcLen, size_t origSize, int dicBit, std::vector<uint8_t>& out) {
        src_ = src;
        srcLen_ = srcLen;
        srcPos_ = 0;
        bitBuf_ = 0;
        bitCount_ = 0;

        dicBit_ = dicBit;
        dicSize_ = 1u << dicBit_;
        np_ = (dicBit_ <= 12) ? 14 : (dicBit_ <= 13 ? 14 : (dicBit_ == 15 ? 16 : 17));
        pbit_ = (dicBit_ <= 13) ? 4 : 5;

        out.clear();
        out.reserve(origSize);
        std::vector<uint8_t> ring(dicSize_, 0);
        uint32_t ringPos = 0;
        uint32_t blockSize = 0;

        while (out.size() < origSize) {
            if (blockSize == 0) {
                blockSize = getBits(16);
                if (blockSize == 0) break;
                if (!readPtLen(kNT, kTBit, 3)) return false;
                if (!readCLen()) return false;
                if (!readPtLen(np_, pbit_, -1)) return false;
            }
            --blockSize;
            uint16_t c = decodeC();
            if (c < 256) {
                uint8_t b = static_cast<uint8_t>(c);
                out.push_back(b);
                ring[ringPos] = b;
                ringPos = (ringPos + 1) & (dicSize_ - 1);
            } else {
                uint32_t len = c - 256 + 3;
                uint32_t off = decodeP();
                uint32_t srcIdx = (ringPos - off - 1) & (dicSize_ - 1);
                for (uint32_t k = 0; k < len && out.size() < origSize; ++k) {
                    uint8_t b = ring[srcIdx];
                    srcIdx = (srcIdx + 1) & (dicSize_ - 1);
                    out.push_back(b);
                    ring[ringPos] = b;
                    ringPos = (ringPos + 1) & (dicSize_ - 1);
                }
            }
        }
        return out.size() == origSize;
    }

private:
    static constexpr int kNC = 510;
    static constexpr int kNT = 19;
    static constexpr int kTBit = 5;
    static constexpr int kCBit = 9;
    static constexpr int kMaxBit = 16;

    const uint8_t* src_ = nullptr;
    size_t srcLen_ = 0;
    size_t srcPos_ = 0;
    uint64_t bitBuf_ = 0;
    int bitCount_ = 0;

    int dicBit_ = 13;
    uint32_t dicSize_ = 8192;
    int np_ = 14;
    int pbit_ = 4;

    uint8_t ptLen_[kNT]{};
    uint8_t cLen_[kNC]{};
    uint16_t ptTable_[256]{};
    uint16_t cTable_[4096]{};
    uint16_t left_[2 * kNC]{};
    uint16_t right_[2 * kNC]{};

    void fillBits(int n) {
        while (bitCount_ < n) {
            uint8_t b = (srcPos_ < srcLen_) ? src_[srcPos_++] : 0;
            bitBuf_ = (bitBuf_ << 8) | b;
            bitCount_ += 8;
        }
    }

    uint32_t peekBits(int n) {
        fillBits(n);
        return static_cast<uint32_t>((bitBuf_ >> (bitCount_ - n)) & ((1ull << n) - 1ull));
    }

    uint32_t getBits(int n) {
        if (n == 0) return 0;
        uint32_t v = peekBits(n);
        bitCount_ -= n;
        return v;
    }

    bool makeTable(int nchar, const uint8_t* bitlen, int tableBits, uint16_t* table) {
        uint16_t count[17]{};
        uint16_t weight[17]{};
        uint16_t start[18]{};

        for (int i = 0; i < nchar; ++i) {
            if (bitlen[i] > 16) return false;
            count[bitlen[i]]++;
        }
        start[1] = 0;
        for (int i = 1; i <= 16; ++i) {
            start[i + 1] = uint16_t(start[i] + (count[i] << (16 - i)));
        }
        if (start[17] != 0) {
            // Valid only when 0 or 1 symbol is coded; handled gracefully
        }

        int jutBits = 16 - tableBits;
        for (int i = 1; i <= tableBits; ++i) {
            start[i] >>= jutBits;
            weight[i] = uint16_t(1u << (tableBits - i));
        }
        for (int i = tableBits + 1; i <= 16; ++i) {
            weight[i] = uint16_t(1u << (16 - i));
        }

        uint32_t tableSize = 1u << tableBits;
        uint32_t i0 = start[tableBits + 1] >> jutBits;
        if (i0 != 0) {
            i0 &= (tableSize - 1);
            for (uint32_t k = i0; k < tableSize; ++k) table[k] = 0;
        }

        uint16_t avail = uint16_t(nchar);
        uint16_t mask = uint16_t(1u << (15 - tableBits));
        for (int ch = 0; ch < nchar; ++ch) {
            int len = bitlen[ch];
            if (len == 0) continue;
            uint32_t nextCode = start[len] + weight[len];
            if (len <= tableBits) {
                if (nextCode > tableSize) return false;
                for (uint32_t k = start[len]; k < nextCode; ++k) {
                    table[k] = uint16_t(ch);
                }
            } else {
                uint32_t k = start[len];
                uint16_t* p = &table[k >> jutBits];
                int rem = len - tableBits;
                while (rem != 0) {
                    if (*p == 0) {
                        if (avail >= 2 * kNC) return false;
                        right_[avail] = left_[avail] = 0;
                        *p = avail++;
                    }
                    if (k & mask) p = &right_[*p];
                    else p = &left_[*p];
                    k <<= 1;
                    --rem;
                }
                *p = uint16_t(ch);
            }
            start[len] = uint16_t(nextCode);
        }
        return true;
    }

    bool readPtLen(int nn, int nbit, int iSpecial) {
        int n = int(getBits(nbit));
        if (n == 0) {
            uint16_t c = uint16_t(getBits(nbit));
            std::memset(ptLen_, 0, sizeof(ptLen_));
            for (int i = 0; i < 256; ++i) ptTable_[i] = c;
            return true;
        }
        if (n > nn) return false;
        int i = 0;
        while (i < n) {
            int c = int(peekBits(3));
            if (c == 7) {
                getBits(3);
                while (getBits(1) == 1) {
                    ++c;
                    if (c > 16) return false;
                }
            } else {
                getBits(3);
            }
            ptLen_[i++] = uint8_t(c);
            if (i == iSpecial) {
                int zeroRun = int(getBits(2));
                while (zeroRun-- > 0 && i < nn) ptLen_[i++] = 0;
            }
        }
        while (i < nn) ptLen_[i++] = 0;
        return makeTable(nn, ptLen_, 8, ptTable_);
    }

    bool readCLen() {
        int n = int(getBits(kCBit));
        if (n == 0) {
            uint16_t c = uint16_t(getBits(kCBit));
            std::memset(cLen_, 0, sizeof(cLen_));
            for (int i = 0; i < 4096; ++i) cTable_[i] = c;
            return true;
        }
        if (n > kNC) return false;
        int i = 0;
        while (i < n) {
            uint16_t c = ptTable_[peekBits(8)];
            if (c >= kNT) {
                uint32_t bits = peekBits(16);
                uint32_t mask = 1u << (16 - 9);
                do {
                    c = (bits & mask) ? right_[c] : left_[c];
                    mask >>= 1;
                } while (c >= kNT && mask != 0);
            }
            getBits(ptLen_[c]);
            if (c <= 2) {
                int run = (c == 0) ? 1 : (c == 1 ? int(getBits(4)) + 3 : int(getBits(kCBit)) + 20);
                while (run-- > 0 && i < kNC) cLen_[i++] = 0;
            } else {
                cLen_[i++] = uint8_t(c - 2);
            }
        }
        while (i < kNC) cLen_[i++] = 0;
        return makeTable(kNC, cLen_, 12, cTable_);
    }

    uint16_t decodeC() {
        uint16_t j = cTable_[peekBits(12)];
        if (j >= kNC) {
            uint32_t bits = peekBits(16);
            uint32_t mask = 1u << (16 - 13);
            do {
                j = (bits & mask) ? right_[j] : left_[j];
                mask >>= 1;
            } while (j >= kNC && mask != 0);
        }
        getBits(cLen_[j]);
        return j;
    }

    uint32_t decodeP() {
        uint16_t j = ptTable_[peekBits(8)];
        if (j >= np_) {
            uint32_t bits = peekBits(16);
            uint32_t mask = 1u << (16 - 9);
            do {
                j = (bits & mask) ? right_[j] : left_[j];
                mask >>= 1;
            } while (j >= np_ && mask != 0);
        }
        getBits(ptLen_[j]);
        if (j <= 1) return j;
        return (1u << (j - 1)) + getBits(j - 1);
    }
};

} // namespace

bool LhaReader::loadFromFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return false;
    auto sz = f.tellg();
    if (sz <= 0) return false;
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(buf.data()), sz);
    return loadFromMemory(buf);
}

bool LhaReader::loadFromMemory(const std::vector<uint8_t>& arc) {
    files_.clear();
    size_t pos = 0;
    const size_t n = arc.size();

    while (pos + 21 < n) {
        if (arc[pos] == 0) break;
        if (arc[pos + 2] != '-' || arc[pos + 6] != '-') break;

        std::string method(reinterpret_cast<const char*>(arc.data() + pos + 2), 5);
        uint32_t packedSize = readLE32(arc.data() + pos + 7);
        uint32_t origSize   = readLE32(arc.data() + pos + 11);
        uint8_t level       = arc[pos + 20];

        std::string dirName, fileName;
        size_t dataOffset = 0;
        uint32_t actualPacked = packedSize;

        if (level == 0) {
            uint8_t hdrLen = arc[pos];
            uint8_t nameLen = arc[pos + 21];
            if (pos + 22 + nameLen > n) break;
            fileName.assign(reinterpret_cast<const char*>(arc.data() + pos + 22), nameLen);
            dataOffset = pos + 2 + hdrLen;
        } else if (level == 1) {
            uint8_t hdrLen = arc[pos];
            uint8_t nameLen = arc[pos + 21];
            if (pos + 22 + nameLen > n) break;
            fileName.assign(reinterpret_cast<const char*>(arc.data() + pos + 22), nameLen);
            size_t extPos = pos + 2 + hdrLen - 2;
            uint32_t extTotal = 0;
            while (extPos + 2 <= n) {
                uint16_t extSize = readLE16(arc.data() + extPos);
                extPos += 2;
                if (extSize == 0) break;
                if (extPos + extSize > n) break;
                uint8_t extType = arc[extPos];
                if (extType == 0x01 && extSize > 3) {
                    fileName.assign(reinterpret_cast<const char*>(arc.data() + extPos + 1), extSize - 3);
                } else if (extType == 0x02 && extSize > 3) {
                    dirName.assign(reinterpret_cast<const char*>(arc.data() + extPos + 1), extSize - 3);
                }
                extPos += extSize - 2;
                extTotal += extSize;
            }
            dataOffset = extPos;
            if (actualPacked >= extTotal) actualPacked -= extTotal;
        } else if (level == 2) {
            uint16_t totalHdr = readLE16(arc.data() + pos);
            size_t extPos = pos + 24;
            while (extPos + 2 <= pos + totalHdr && extPos + 2 <= n) {
                uint16_t extSize = readLE16(arc.data() + extPos);
                extPos += 2;
                if (extSize == 0) break;
                if (extPos + extSize > n) break;
                uint8_t extType = arc[extPos];
                if (extType == 0x01 && extSize > 3) {
                    fileName.assign(reinterpret_cast<const char*>(arc.data() + extPos + 1), extSize - 3);
                } else if (extType == 0x02 && extSize > 3) {
                    dirName.assign(reinterpret_cast<const char*>(arc.data() + extPos + 1), extSize - 3);
                }
                extPos += extSize - 2;
            }
            dataOffset = pos + totalHdr;
        } else {
            break;
        }

        if (dataOffset + actualPacked > n) break;

        std::string fullPath = dirName.empty() ? fileName : (dirName + "/" + fileName);
        for (char& c : fullPath) {
            if (static_cast<unsigned char>(c) == 0xFF || c == '\\') c = '/';
        }

        if (method != "-lhd-" && origSize > 0) {
            std::vector<uint8_t> decoded;
            bool ok = false;
            if (method == "-lh0-") {
                decoded.assign(arc.data() + dataOffset, arc.data() + dataOffset + actualPacked);
                ok = true;
            } else if (method == "-lh4-") {
                LhDecoder dec; ok = dec.decode(arc.data() + dataOffset, actualPacked, origSize, 12, decoded);
            } else if (method == "-lh5-") {
                LhDecoder dec; ok = dec.decode(arc.data() + dataOffset, actualPacked, origSize, 13, decoded);
            } else if (method == "-lh6-") {
                LhDecoder dec; ok = dec.decode(arc.data() + dataOffset, actualPacked, origSize, 15, decoded);
            } else if (method == "-lh7-") {
                LhDecoder dec; ok = dec.decode(arc.data() + dataOffset, actualPacked, origSize, 16, decoded);
            }
            if (ok) {
                files_[normLower(fullPath)] = LhaFileEntry{fullPath, std::move(decoded)};
            }
        }
        pos = dataOffset + actualPacked;
    }

    return !files_.empty();
}

} // namespace pd
