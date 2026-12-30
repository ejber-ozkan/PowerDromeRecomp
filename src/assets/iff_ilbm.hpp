#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace pd {

struct ColorRGB {
    uint8_t r = 0, g = 0, b = 0;
};

struct ColorRange {
    uint16_t rate = 0;
    uint16_t flags = 0;
    uint8_t low = 0;
    uint8_t high = 0;
};

struct ImageRGBA {
    int width = 0;
    int height = 0;
    int hotspotX = 0;
    int hotspotY = 0;
    uint8_t transparentIndex = 0;
    bool hasTransparency = false;
    std::vector<uint8_t> rgba;     // width * height * 4
    std::vector<uint8_t> indexed;  // optional width * height palette indices (empty for custom PNGs)
    std::vector<ColorRGB> palette; // original Amiga CMAP
    std::vector<ColorRange> crng;  // Amiga color-cycling ranges
};

// Decode a single Amiga IFF ILBM image from raw bytes
bool decodeIffIlbm(const uint8_t* data, size_t size, ImageRGBA& out, size_t* bytesConsumed = nullptr);

// Decode a concatenated IFF ILBM library (PDArtwork/boblib = 86, PDArtwork/BobLib2 = 9)
bool decodeBobLibrary(const std::vector<uint8_t>& data, std::vector<ImageRGBA>& outSprites);

// Decode PDArtwork/PanelComp (ByteRun1 RLE 4-bitplane cockpit dashboard overlay) using cockpit palette
bool decodePanelComp(const std::vector<uint8_t>& data, const std::vector<ColorRGB>& palette, ImageRGBA& out);

} // namespace pd
