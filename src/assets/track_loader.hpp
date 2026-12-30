#pragma once
#include "math3d.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace pd {

struct TrackPlane {
    Vec3 normal;   // decoded from Q14 fixed point
    int32_t dist = 0;
};

struct TrackSegment {
    // 4 cross-section vertices:
    // v[0] = top-right, v[1] = top-left, v[2] = bottom-left, v[3] = bottom-right
    std::array<Vec3, 4> v{};
    uint16_t flags = 0;
    // 4 wall color indices (<0 = open/skip, 0..15 = palette color, 16 = pit/overhead lights, >=32 = striped/special):
    // faceColor[0] = roof (v0,v1,v1',v0')
    // faceColor[1] = left wall (v1,v2,v2',v1')
    // faceColor[2] = floor (v2,v3,v3',v2')
    // faceColor[3] = right wall (v0,v0',v3',v3)
    std::array<int16_t, 4> faceColor{-1, 1, 2, 4};
    std::array<TrackPlane, 4> collisionPlanes{};
    uint8_t zone = 0;
};

struct PlanetTheme {
    std::string name;
    std::string atmosphere;
    Vec3 skyTop;
    Vec3 skyHorizon;
    Vec3 fogColor;
    Vec3 sunDir;
    Vec3 sunColor;
    float fogDensity = 0.00018f;
};

struct TrackData {
    std::string name;
    int trackIndex = 0;
    int pitEntrySeg = -1; // Exact $0280(a6) flashing left-wall pit-entry segment (PD table 0x2016)
    int pitExitSeg  = 2;  // Exact $0112(a6) pit-exit merge segment (PD table 0x2024)
    std::vector<TrackSegment> segments;
    std::array<uint16_t, 3> trailer{};
    PlanetTheme theme;
};

struct DemoFrame {
    Vec3 pos;
    float rot3x3[9]{}; // Q14 -> float row-major 3x3
    Quat orientation;
};

struct DemoLap {
    std::vector<DemoFrame> frames;

    // Smoothly sample position & orientation at fractional frame index [0 .. frames.size())
    void sampleSmooth(float frameFloat, Vec3& outPos, Quat& outRot) const;
};

struct MeshData {
    uint16_t count = 0;
    uint16_t flags = 0;
    std::vector<uint32_t> offsets;
    std::vector<uint16_t> types;
    std::vector<uint8_t> rawGeometry;
};

bool decodeTrackFile(const std::vector<uint8_t>& data, const std::string& name, int trackIndex, TrackData& out);
bool decodeDemoLap(const std::vector<uint8_t>& data, DemoLap& out);
bool decodeMeshFile(const std::vector<uint8_t>& data, MeshData& out);
std::vector<uint8_t> decodeHighScoresXor(const std::vector<uint8_t>& data);
PlanetTheme getPlanetTheme(int trackIndex);

} // namespace pd
