#pragma once
#include "assets/track_loader.hpp"
#include "game/settings.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace pd {

// Authentic Powerdrome highscores.tab (220 bytes, XOR 0x2A)
struct LapRecord {
    float bestLapSec = 99.99f;
    std::string holderName = "MJP";
};

class HighScoreTable {
public:
    bool loadFromBytes(const std::vector<uint8_t>& xorBytes);
    bool loadFromFile(const std::string& path);
    bool saveToFile(const std::string& path) const;

    bool submitLapRecord(int trackIndex, float lapSec, const std::string& name = "PLAYER");
    const LapRecord& record(int trackIndex) const { return records_[std::clamp(trackIndex, 0, 6)]; }

private:
    std::array<LapRecord, 7> records_{};
    std::vector<uint8_t> rawDecoded_;
};

// Championship Series Standings (Player + 4 AI Rivals across 7 planets)
struct ChampionshipPilot {
    std::string name;
    std::string ship;
    int points = 0;
    bool isPlayer = false;
};

class ChampionshipState {
public:
    void startNewSeries();
    void recordRaceResult(int playerRank, const std::vector<float>& rivalProgress, float playerProgress);
    void advanceTrack();

    bool active() const { return active_; }
    void setActive(bool a) { active_ = a; }
    int  currentRound() const { return round_; } // 0..6
    bool seriesComplete() const { return round_ >= 7; }
    const std::vector<ChampionshipPilot>& standings() const { return pilots_; }

private:
    bool active_ = false;
    int round_ = 0;
    std::vector<ChampionshipPilot> pilots_;
};

// Smooth 60+ FPS Animator for Amiga .Msh moving gates/crushers (Champ2.Msh, Champ3.Msh, Champ4.Msh)
struct MshGateFrame {
    uint16_t segId = 0;
    std::array<Vec3, 8> verts{}; // 2 consecutive segments x 4 cross-section vertices
};

class MeshAnimator {
public:
    bool loadFromMesh(const MeshData& msh);
    void clear() { frames_.clear(); }
    bool hasAnimation() const { return frames_.size() >= 2; }

    // Smoothly interpolates moving gate vertices into the live TrackData copy at arbitrary FPS!
    bool applySmooth(TrackData& track, float timeSec) const;

private:
    std::vector<MshGateFrame> frames_;
};

// Check whether selected AtmosFilter matches a track's planet atmosphere
bool isFilterMatched(const TrackData& track, AtmosFilter filter);

} // namespace pd
