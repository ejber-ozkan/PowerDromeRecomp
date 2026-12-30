#include "assets/track_loader.hpp"
#include <cmath>

namespace pd {

PlanetTheme getPlanetTheme(int trackIndex) {
    // From PD string table (0x2ef4..0x3289):
    // 0: Terra (Oxygen), 1: Terra (Oxygen), 2: Greenhouse (Methane),
    // 3: Sunrise (Ammonia), 4: Brisbania (Oxygen), 5: Vaagner (Sulphur),
    // 6: Vanderbilt (Oxygen), 7: Pits
    switch (trackIndex) {
        case 0: // Terra I
            return {"Champ0 - Terra", "OXYGEN", {0.03f, 0.14f, 0.42f}, {0.26f, 0.56f, 0.88f},
                    {0.18f, 0.42f, 0.72f}, normalize({0.45f, 0.75f, 0.35f}), {1.0f, 0.96f, 0.88f}, 0.00011f};
        case 1: // Terra II
            return {"Champ1 - Terra", "OXYGEN", {0.02f, 0.10f, 0.35f}, {0.20f, 0.48f, 0.82f},
                    {0.14f, 0.36f, 0.65f}, normalize({-0.5f, 0.68f, 0.45f}), {1.0f, 0.93f, 0.82f}, 0.00012f};
        case 2: // Greenhouse (Methane)
            return {"Champ2 - Greenhouse", "METHANE", {0.02f, 0.22f, 0.18f}, {0.16f, 0.64f, 0.45f},
                    {0.10f, 0.48f, 0.34f}, normalize({0.3f, 0.8f, -0.4f}), {0.82f, 1.0f, 0.86f}, 0.00015f};
        case 3: // Sunrise (Ammonia)
            return {"Champ3 - Sunrise", "AMMONIA", {0.24f, 0.05f, 0.18f}, {0.92f, 0.42f, 0.18f},
                    {0.68f, 0.30f, 0.18f}, normalize({0.7f, 0.35f, 0.6f}), {1.0f, 0.75f, 0.52f}, 0.00014f};
        case 4: // Brisbania (Oxygen)
            return {"Champ4 - Brisbania", "OXYGEN", {0.05f, 0.18f, 0.48f}, {0.42f, 0.68f, 0.92f},
                    {0.28f, 0.52f, 0.78f}, normalize({-0.35f, 0.82f, 0.3f}), {1.0f, 0.98f, 0.92f}, 0.00010f};
        case 5: // Vaagner (Sulphur)
            return {"Champ5 - Vaagner", "SULPHUR", {0.22f, 0.18f, 0.02f}, {0.82f, 0.68f, 0.16f},
                    {0.58f, 0.48f, 0.12f}, normalize({0.5f, 0.6f, -0.5f}), {1.0f, 0.92f, 0.55f}, 0.00017f};
        case 6: // Vanderbilt (Oxygen)
            return {"Champ6 - Vanderbilt", "OXYGEN", {0.03f, 0.04f, 0.16f}, {0.18f, 0.28f, 0.58f},
                    {0.10f, 0.18f, 0.42f}, normalize({0.2f, 0.65f, 0.7f}), {0.86f, 0.92f, 1.0f}, 0.00013f};
        default: // Pits
            return {"Pits", "OXYGEN", {0.04f, 0.06f, 0.12f}, {0.14f, 0.20f, 0.32f},
                    {0.08f, 0.12f, 0.20f}, normalize({0.0f, 1.0f, 0.2f}), {0.95f, 0.95f, 1.0f}, 0.00016f};
    }
}

bool decodeTrackFile(const std::vector<uint8_t>& data, const std::string& name, int trackIndex, TrackData& out) {
    if (data.size() < 14) return false;
    uint32_t n = readBE32(data.data() + 0);
    uint32_t n4 = readBE32(data.data() + 4);
    if (n == 0 || n > 4096 || n4 != n * 4) return false;

    const size_t minNeeded = 8 + size_t(n) * 75 + 6;
    if (data.size() < minNeeded) return false;

    out = TrackData{};
    out.name = name;
    out.trackIndex = trackIndex;
    out.theme = getPlanetTheme(trackIndex);
    // Exact per-track pit-entry (flashing left wall) & pit-exit merge segments from PD tables 0x2016 & 0x2024!
    static constexpr int kPitEntryTable[7] = {48, 135, 136, 6, 13, 162, 74};
    static constexpr int kPitExitTable[7]  = {49, 142, 143, 4, 20, 163, 75};
    if (trackIndex >= 0 && trackIndex < 7) {
        out.pitEntrySeg = kPitEntryTable[trackIndex] % int(n);
        out.pitExitSeg  = kPitExitTable[trackIndex]  % int(n);
    } else {
        out.pitEntrySeg = 22; // Pits.Trk segs 22..23 flash red/black (+0x00b0 at 0x11a92)
        out.pitExitSeg  = -1;
    }
    out.segments.resize(n);

    size_t offX     = 8;
    size_t offY     = offX + size_t(n) * 8;
    size_t offZ     = offY + size_t(n) * 8;
    size_t offFlags = offZ + size_t(n) * 8;
    size_t offAttr8 = offFlags + size_t(n) * 2;
    size_t offSeg40 = offAttr8 + size_t(n) * 8;
    size_t offZone  = offSeg40 + size_t(n) * 40;
    size_t offTail  = offZone + size_t(n);

    for (uint32_t i = 0; i < n; ++i) {
        TrackSegment& seg = out.segments[i];
        for (int k = 0; k < 4; ++k) {
            int16_t x = readBE16s(data.data() + offX + (i * 4 + k) * 2);
            int16_t y = readBE16s(data.data() + offY + (i * 4 + k) * 2);
            int16_t z = readBE16s(data.data() + offZ + (i * 4 + k) * 2);
            // Convert Amiga left-handed (+X right, +Y up, +Z forward) -> OpenGL right-handed (+X right, +Y up, -Z forward)
            seg.v[k] = {float(x), float(y), -float(z)};
            seg.faceColor[k] = readBE16s(data.data() + offAttr8 + (i * 4 + k) * 2);
        }
        seg.flags = readBE16(data.data() + offFlags + i * 2);
        for (int p = 0; p < 4; ++p) {
            const uint8_t* pp = data.data() + offSeg40 + i * 40 + p * 10;
            seg.collisionPlanes[p].normal = {
                readBE16s(pp + 0) / 16384.0f,
                readBE16s(pp + 2) / 16384.0f,
                readBE16s(pp + 4) / 16384.0f
            };
            seg.collisionPlanes[p].dist = readBE32s(pp + 6);
        }
        seg.zone = data[offZone + i];
    }

    out.trailer[0] = readBE16(data.data() + offTail + 0);
    out.trailer[1] = readBE16(data.data() + offTail + 2);
    out.trailer[2] = readBE16(data.data() + offTail + 4);
    return true;
}

bool decodeDemoLap(const std::vector<uint8_t>& data, DemoLap& out) {
    if (data.size() < 4) return false;
    uint32_t count = readBE32(data.data());
    if (count == 0 || data.size() < 4 + size_t(count) * 24) return false;

    out.frames.resize(count);
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t* p = data.data() + 4 + i * 24;
        DemoFrame& f = out.frames[i];
        f.pos = {
            float(readBE16s(p + 0)),
            float(readBE16s(p + 2)),
            -float(readBE16s(p + 4))
        };
        for (int k = 0; k < 9; ++k) {
            f.rot3x3[k] = float(readBE16s(p + 6 + k * 2)) / 16384.0f;
        }
        f.orientation = Quat::fromMat3RowMajor(f.rot3x3);
    }
    return true;
}

void DemoLap::sampleSmooth(float frameFloat, Vec3& outPos, Quat& outRot) const {
    if (frames.empty()) {
        outPos = {0, 0, 0};
        outRot = Quat{};
        return;
    }
    const int n = int(frames.size());
    float wrapped = std::fmod(frameFloat, float(n));
    if (wrapped < 0.0f) wrapped += float(n);

    int i1 = int(std::floor(wrapped)) % n;
    int i0 = (i1 - 1 + n) % n;
    int i2 = (i1 + 1) % n;
    int i3 = (i1 + 2) % n;
    float t = wrapped - std::floor(wrapped);

    // Catmull-Rom cubic spline for silky 60/120/144+ FPS camera motion!
    const Vec3& p0 = frames[i0].pos;
    const Vec3& p1 = frames[i1].pos;
    const Vec3& p2 = frames[i2].pos;
    const Vec3& p3 = frames[i3].pos;
    float t2 = t * t;
    float t3 = t2 * t;
    outPos = ((p1 * 2.0f) +
              (p2 - p0) * t +
              (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * t2 +
              (-p0 + p1 * 3.0f - p2 * 3.0f + p3) * t3) * 0.5f;

    outRot = Quat::slerp(frames[i1].orientation, frames[i2].orientation, t);
}

bool decodeMeshFile(const std::vector<uint8_t>& data, MeshData& out) {
    if (data.size() < 4) return false;
    out = MeshData{};
    out.count = readBE16(data.data() + 0);
    out.flags = readBE16(data.data() + 2);
    size_t pos = 4;
    if (pos + size_t(out.count) * 6 > data.size()) return false;
    out.offsets.resize(out.count);
    for (uint16_t i = 0; i < out.count; ++i) {
        out.offsets[i] = readBE32(data.data() + pos);
        pos += 4;
    }
    out.types.resize(out.count);
    for (uint16_t i = 0; i < out.count; ++i) {
        out.types[i] = readBE16(data.data() + pos);
        pos += 2;
    }
    out.rawGeometry.assign(data.begin() + pos, data.end());
    return true;
}

std::vector<uint8_t> decodeHighScoresXor(const std::vector<uint8_t>& data) {
    std::vector<uint8_t> out = data;
    for (uint8_t& b : out) b ^= 0x2A;
    return out;
}

} // namespace pd
