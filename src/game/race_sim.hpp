#pragma once
#include "assets/track_loader.hpp"
#include "game/physics.hpp"
#include "math3d.hpp"
#include <string>
#include <vector>

namespace pd {

struct AiRacer {
    std::string pilotName;
    std::string shipName;
    Vec3 primaryColor;
    Vec3 accentColor;

    float prevSegT = 0.0f;
    float segT = 0.0f;
    float prevLane = 0.0f;
    float lane = 0.0f;         // lateral offset inside track (-320 .. +320)
    float targetLane = 0.0f;
    float baseWorldSpeed = 3600.0f; // world units / sec (segment-length independent!)
    float laneTimer = 0.0f;

    int lap = 1;
    float totalProgress = 0.0f;

    void getInterpolatedTransform(const TrackData& track, float alpha, Vec3& outPos, Vec3& outFwd, Vec3& outUp) const;
};

struct ShipRenderInstance {
    Vec3 pos;
    Vec3 fwd;
    Vec3 up;
    Vec3 shadowPos;   // Grounded drop-shadow position directly on the track floor!
    Vec3 shadowUp;
    Vec3 primaryColor;
    Vec3 accentColor;
    float thrustGlow = 1.0f;
};

enum class RacePhase {
    Countdown,
    Racing,
    Finished
};

class RaceSim {
public:
    void startRace(const TrackData& track, int totalLaps = 3, int playerGridPos = 5);
    void startSoloSession(const TrackData& track, int totalLaps = 99);
    int  computeQualifyingGridPos(const TrackData& track) const;
    void stepFixed(const TrackData& track, const PilotInput& input, float dt, bool stormActive, float timeSec);

    PlayerShip& player() { return player_; }
    const PlayerShip& player() const { return player_; }
    const std::vector<AiRacer>& rivals() const { return rivals_; }

    RacePhase phase() const { return phase_; }
    float countdownSec() const { return countdownSec_; }
    float elapsedTimeSec() const { return elapsedTime_; }
    float currentLapTimeSec() const { return currentLapTime_; }
    float bestLapTimeSec() const { return bestLapTime_; }
    int   playerRank() const { return playerRank_; } // 1..5

    bool countdownBeepTriggered() const { return beepTriggered_; }
    bool goBeepTriggered() const { return goTriggered_; }
    bool lapCompletedThisTick() const { return lapCompletedThisTick_; }
    bool raceFinishedThisTick() const { return raceFinishedThisTick_; }

    // Authentic PD 0xd776..0xd7f0 nearest rival 3D Doppler telemetry (Ch 2 audio)
    float nearestRivalDist() const { return nearestRivalDist_; }
    float nearestRivalApproachSpeed() const { return nearestRivalApproachSpeed_; }

    void collectShipInstances(const TrackData& track, float alpha, std::vector<ShipRenderInstance>& out) const;

private:
    PlayerShip player_{};
    std::vector<AiRacer> rivals_;
    RacePhase phase_ = RacePhase::Countdown;
    float countdownSec_ = 3.0f;
    int lastCountdownInt_ = 4;
    float elapsedTime_ = 0.0f;
    float currentLapTime_ = 0.0f;
    float bestLapTime_ = 0.0f;
    int prevPlayerLap_ = 1;
    int playerRank_ = 5;
    bool beepTriggered_ = false;
    bool goTriggered_ = false;
    bool lapCompletedThisTick_ = false;
    bool raceFinishedThisTick_ = false;
    float nearestRivalDist_ = 99999.0f;
    float prevNearestRivalDist_ = 99999.0f;
    float nearestRivalApproachSpeed_ = 0.0f;
};

} // namespace pd
