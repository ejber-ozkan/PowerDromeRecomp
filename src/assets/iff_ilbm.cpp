#include "assets/iff_ilbm.hpp"
#include "math3d.hpp"
#include <algorithm>
#include <cstring>

namespace pd {

namespace {

// Standard Amiga IFF ByteRun1 (PackBits) decompression
bool unpackByteRun1(const uint8_t* src, size_t srcLen, uint8_t* dst, size_t dstLen) {
    size_t si = 0, di = 0;
    while (di < dstLen && si < srcLen) {
        int8_t n = static_cast<int8_t>(src[si++]);
        if (n >= 0) {
            size_t count = size_t(n) + 1;
            if (si + count > srcLen) count = srcLen - si;
            if (di + count > dstLen) count = dstLen - di;
            std::memcpy(dst + di, src + si, count);
            si += count;
            di += count;
        } else if (n != -128) {
            size_t count = size_t(-n) + 1;
            if (si >= srcLen) break;
            uint8_t val = src[si++];
            if (di + count > dstLen) count = dstLen - di;
            std::memset(dst + di, val, count);
            di += count;
        }
    }
    return di == dstLen;
}

} // namespace

bool decodeIffIlbm(const uint8_t* data, size_t size, ImageRGBA& out, size_t* bytesConsumed) {
    if (size < 12 || std::memcmp(data, "FORM", 4) != 0) return false;
    uint32_t formSize = readBE32(data + 4);
    if (std::memcmp(data + 8, "ILBM", 4) != 0) return false;

    size_t formEnd = std::min<size_t>(size, 8 + size_t(formSize));
    if (bytesConsumed) {
        size_t next = formEnd + (formEnd & 1);
        *bytesConsumed = std::min(next, size);
    }

    uint16_t w = 0, h = 0;
    uint8_t nPlanes = 0, masking = 0, compression = 0;
    uint16_t transpColor = 0;
    const uint8_t* bodyPtr = nullptr;
    size_t bodySize = 0;

    out = ImageRGBA{};
    size_t pos = 12;
    while (pos + 8 <= formEnd) {
        const char* cid = reinterpret_cast<const char*>(data + pos);
        uint32_t csz = readBE32(data + pos + 4);
        const uint8_t* cdata = data + pos + 8;
        if (pos + 8 + csz > formEnd) break;

        if (std::memcmp(cid, "BMHD", 4) == 0 && csz >= 20) {
            w = readBE16(cdata + 0);
            h = readBE16(cdata + 2);
            nPlanes = cdata[8];
            masking = cdata[9];
            compression = cdata[10];
            transpColor = readBE16(cdata + 12);
        } else if (std::memcmp(cid, "CMAP", 4) == 0) {
            size_t count = csz / 3;
            out.palette.resize(count);
            for (size_t i = 0; i < count; ++i) {
                out.palette[i] = {cdata[i * 3 + 0], cdata[i * 3 + 1], cdata[i * 3 + 2]};
            }
        } else if (std::memcmp(cid, "GRAB", 4) == 0 && csz >= 4) {
            out.hotspotX = readBE16s(cdata + 0);
            out.hotspotY = readBE16s(cdata + 2);
        } else if (std::memcmp(cid, "CRNG", 4) == 0 && csz >= 8) {
            ColorRange cr;
            cr.rate = readBE16(cdata + 2);
            cr.flags = readBE16(cdata + 4);
            cr.low = cdata[6];
            cr.high = cdata[7];
            out.crng.push_back(cr);
        } else if (std::memcmp(cid, "BODY", 4) == 0) {
            bodyPtr = cdata;
            bodySize = csz;
        }

        pos += 8 + csz + (csz & 1);
    }

    if (!bodyPtr || w == 0 || h == 0 || nPlanes == 0 || nPlanes > 8) return false;

    const size_t rowBytes = ((size_t(w) + 15) / 16) * 2;
    const size_t totalPlanes = size_t(nPlanes) + ((masking == 1) ? 1 : 0);
    const size_t rawSize = size_t(h) * totalPlanes * rowBytes;

    std::vector<uint8_t> planar(rawSize, 0);
    if (compression == 0) {
        std::memcpy(planar.data(), bodyPtr, std::min(rawSize, bodySize));
    } else if (compression == 1) {
        unpackByteRun1(bodyPtr, bodySize, planar.data(), rawSize);
    } else {
        return false;
    }

    out.width = w;
    out.height = h;
    out.transparentIndex = static_cast<uint8_t>(transpColor);
    out.hasTransparency = (masking == 1 || masking == 2);
    out.indexed.assign(size_t(w) * size_t(h), 0);
    out.rgba.resize(size_t(w) * size_t(h) * 4);

    for (int y = 0; y < h; ++y) {
        const uint8_t* rowBase = planar.data() + size_t(y) * totalPlanes * rowBytes;
        for (int x = 0; x < w; ++x) {
            size_t byteIdx = size_t(x >> 3);
            uint8_t bitMask = uint8_t(0x80 >> (x & 7));
            uint8_t colorIdx = 0;
            for (int p = 0; p < nPlanes; ++p) {
                if (rowBase[size_t(p) * rowBytes + byteIdx] & bitMask) {
                    colorIdx |= uint8_t(1u << p);
                }
            }
            bool opaque = true;
            if (masking == 1) {
                opaque = (rowBase[size_t(nPlanes) * rowBytes + byteIdx] & bitMask) != 0;
            } else if (masking == 2) {
                opaque = (colorIdx != out.transparentIndex);
            }

            size_t idx = size_t(y) * size_t(w) + size_t(x);
            out.indexed[idx] = colorIdx;
            ColorRGB c = (colorIdx < out.palette.size()) ? out.palette[colorIdx] : ColorRGB{0, 0, 0};
            out.rgba[idx * 4 + 0] = c.r;
            out.rgba[idx * 4 + 1] = c.g;
            out.rgba[idx * 4 + 2] = c.b;
            out.rgba[idx * 4 + 3] = opaque ? 255 : 0;
        }
    }

    return true;
}

bool decodeBobLibrary(const std::vector<uint8_t>& data, std::vector<ImageRGBA>& outSprites) {
    outSprites.clear();
    size_t pos = 0;
    while (pos + 12 <= data.size() && std::memcmp(data.data() + pos, "FORM", 4) == 0) {
        ImageRGBA img;
        size_t consumed = 0;
        if (!decodeIffIlbm(data.data() + pos, data.size() - pos, img, &consumed) || consumed == 0) {
            break;
        }
        outSprites.push_back(std::move(img));
        pos += consumed;
    }
    return !outSprites.empty();
}

bool decodePanelComp(const std::vector<uint8_t>& data, const std::vector<ColorRGB>& palette, ImageRGBA& out) {
    // PanelComp is ByteRun1-compressed 4-bitplane 320x200 planar data (40 bytes/row * 4 planes * 200 rows = 32000 bytes)
    // Note: actual unpacked size may be a bottom cockpit strip or full 320x200 interleaved/non-interleaved planes.
    // Unpack dynamically to inspect exact byte count.
    std::vector<uint8_t> unpacked;
    unpacked.reserve(32000);
    size_t si = 0;
    while (si < data.size()) {
        int8_t n = static_cast<int8_t>(data[si++]);
        if (n >= 0) {
            size_t cnt = size_t(n) + 1;
            if (si + cnt > data.size()) cnt = data.size() - si;
            unpacked.insert(unpacked.end(), data.data() + si, data.data() + si + cnt);
            si += cnt;
        } else if (n != -128) {
            size_t cnt = size_t(-n) + 1;
            if (si >= data.size()) break;
            uint8_t v = data[si++];
            unpacked.insert(unpacked.end(), cnt, v);
        }
    }
    if (unpacked.size() < 160) return false;

    const int w = 320;
    const size_t rowBytes = 40;
    const int nPlanes = 4;
    const int h = int(unpacked.size() / (rowBytes * nPlanes));
    if (h <= 0) return false;

    out = ImageRGBA{};
    out.width = w;
    out.height = h;
    out.palette = palette;
    out.hasTransparency = true;
    out.indexed.resize(size_t(w) * size_t(h));
    out.rgba.resize(size_t(w) * size_t(h) * 4);

    // Interleaved rows (plane 0..3 per scanline) or sequential planes:
    // PanelComp starts with `d9 ff d9 00 d9 00 d9 00` = 40 bytes of 0xFF (plane 0), 40 bytes of 0x00 (plane 1..3) -> row-interleaved!
    for (int y = 0; y < h; ++y) {
        const uint8_t* rowBase = unpacked.data() + size_t(y) * nPlanes * rowBytes;
        for (int x = 0; x < w; ++x) {
            size_t bi = size_t(x >> 3);
            uint8_t bm = uint8_t(0x80 >> (x & 7));
            uint8_t cidx = 0;
            for (int p = 0; p < nPlanes; ++p) {
                if (rowBase[size_t(p) * rowBytes + bi] & bm) cidx |= uint8_t(1u << p);
            }
            size_t idx = size_t(y) * size_t(w) + size_t(x);
            out.indexed[idx] = cidx;
            ColorRGB c = (cidx < palette.size()) ? palette[cidx] : ColorRGB{0, 0, 0};
            out.rgba[idx * 4 + 0] = c.r;
            out.rgba[idx * 4 + 1] = c.g;
            out.rgba[idx * 4 + 2] = c.b;
            out.rgba[idx * 4 + 3] = (cidx == 0) ? 0 : 255;
        }
    }
    return true;
}

} // namespace pd
