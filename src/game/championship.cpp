#include "game/championship.hpp"
#include "math3d.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

namespace pd {

bool HighScoreTable::loadFromBytes(const std::vector<uint8_t>& xorBytes) {
    if (xorBytes.size() < 220) return false;
    rawDecoded_ = decodeHighScoresXor(xorBytes);
    for (int i = 0; i < 7; ++i) {
        uint32_t cs = readBE32(rawDecoded_.data() + i * 4);
        records_[i].bestLapSec = (cs > 0) ? (float(cs) / 100.0f) : 99.99f;
        const char* np = reinterpret_cast<const char*>(rawDecoded_.data() + 0x28 + i * 10);
        std::string nm(np, strnlen(np, 10));
        while (!nm.empty() && nm.back() == ' ') nm.pop_back();
        records_[i].holderName = nm.empty() ? "MJP" : nm;
    }
    return true;
}

bool HighScoreTable::loadFromFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return false;
    auto sz = f.tellg();
    if (sz < 220) return false;
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(buf.data()), sz);
    return loadFromBytes(buf);
}

bool HighScoreTable::saveToFile(const std::string& path) const {
    std::vector<uint8_t> dec = rawDecoded_;
    if (dec.size() < 220) dec.assign(220, 0);
    for (int i = 0; i < 7; ++i) {
        uint32_t cs = uint32_t(std::round(std::clamp(records_[i].bestLapSec, 0.01f, 9999.0f) * 100.0f));
        dec[i * 4 + 0] = uint8_t((cs >> 24) & 0xFF);
        dec[i * 4 + 1] = uint8_t((cs >> 16) & 0xFF);
        dec[i * 4 + 2] = uint8_t((cs >> 8) & 0xFF);
        dec[i * 4 + 3] = uint8_t(cs & 0xFF);

        std::memset(dec.data() + 0x28 + i * 10, 0, 10);
        size_t n = std::min<size_t>(records_[i].holderName.size(), 9);
        std::memcpy(dec.data() + 0x28 + i * 10, records_[i].holderName.data(), n);
    }
    std::vector<uint8_t> enc = decodeHighScoresXor(dec); // XOR 0x2A is self-inverse!
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(enc.data()), std::streamsize(enc.size()));
    return true;
}

bool HighScoreTable::submitLapRecord(int trackIndex, float lapSec, const std::string& name) {
    if (trackIndex < 0 || trackIndex >= 7 || lapSec <= 1.0f) return false;
    if (lapSec < records_[trackIndex].bestLapSec) {
        records_[trackIndex].bestLapSec = lapSec;
        records_[trackIndex].holderName = name;
        return true;
    }
    return false;
}

void ChampionshipState::startNewSeries() {
    active_ = true;
    round_ = 0;
    pilots_ = {
        {"PLAYER 1",       "QUADBOOST TURBO",    0, true},
        {"DEVLIN THORN",   "NORTIN 588",         0, false},
        {"KURT STEINHAUS", "FAUSCH MARK III",    0, false},
        {"NILS NEILSEN",   "THAAKSTRIG SPECIAL", 0, false},
        {"POP YOSHIWAKI",  "YASAKI TYPE 7",      0, false},
    };
}

void ChampionshipState::recordRaceResult(int playerRank, const std::vector<float>& rivalProgress, float playerProgress) {
    if (pilots_.size() < 5) startNewSeries();
    static const int kPoints[5] = {9, 6, 4, 3, 2};

    struct Entry { size_t idx; float prog; };
    std::vector<Entry> order;
    order.push_back({0, playerProgress});
    for (size_t i = 0; i < rivalProgress.size() && i < 4; ++i) {
        order.push_back({i + 1, rivalProgress[i]});
    }
    std::sort(order.begin(), order.end(), [](const Entry& a, const Entry& b) { return a.prog > b.prog; });
    for (size_t pos = 0; pos < order.size() && pos < 5; ++pos) {
        pilots_[order[pos].idx].points += kPoints[pos];
    }
}

void ChampionshipState::advanceTrack() {
    if (round_ < 7) ++round_;
}

bool MeshAnimator::loadFromMesh(const MeshData& msh) {
    frames_.clear();
    // Each frame is 0xAA (170) bytes: u16 segId + 8*i16 X + 8*i16 Y + 8*i16 Z + 120 bytes collision planes
    constexpr size_t kFrameStride = 0xAA;
    size_t count = msh.rawGeometry.size() / kFrameStride;
    if (count < 2) return false;
    frames_.resize(count);
    for (size_t f = 0; f < count; ++f) {
        const uint8_t* p = msh.rawGeometry.data() + f * kFrameStride;
        frames_[f].segId = readBE16(p + 0);
        for (int k = 0; k < 8; ++k) {
            int16_t x = readBE16s(p + 2  + k * 2);
            int16_t y = readBE16s(p + 18 + k * 2);
            int16_t z = readBE16s(p + 34 + k * 2);
            frames_[f].verts[k] = {float(x), float(y), -float(z)};
        }
    }
    return true;
}

bool MeshAnimator::applySmooth(TrackData& track, float timeSec) const {
    if (frames_.size() < 2 || track.segments.empty()) return false;
    // Ping-pong triangle wave across the 12 frames (~4.5s open/close cycle)
    const float cycle = float(frames_.size() - 1);
    float phase = std::fmod(timeSec * 4.5f, cycle * 2.0f);
    if (phase > cycle) phase = cycle * 2.0f - phase;
    size_t f0 = std::min<size_t>(size_t(std::floor(phase)), frames_.size() - 2);
    size_t f1 = f0 + 1;
    float t = phase - std::floor(phase);

    const size_t seg0 = frames_[f0].segId;
    const size_t n = track.segments.size();
    if (seg0 >= n) return false;
    const size_t seg1 = (seg0 + 1) % n;

    for (int k = 0; k < 4; ++k) {
        track.segments[seg0].v[k] = lerp(frames_[f0].verts[k],     frames_[f1].verts[k],     t);
        track.segments[seg1].v[k] = lerp(frames_[f0].verts[k + 4], frames_[f1].verts[k + 4], t);
    }
    return true;
}

bool isFilterMatched(const TrackData& track, AtmosFilter filter) {
    if (filter == AtmosFilter::Particle) return true; // Universal partial storm filter
    const std::string& a = track.theme.atmosphere;
    if (a == "OXYGEN")  return filter == AtmosFilter::Oxygen;
    if (a == "METHANE") return filter == AtmosFilter::Methane;
    if (a == "AMMONIA") return filter == AtmosFilter::Ammonia;
    if (a == "SULPHUR") return filter == AtmosFilter::Sulphur;
    return true;
}

} // namespace pd
